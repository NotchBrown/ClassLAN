param(
    [switch]$RN,
    [string]$QtBin = "D:\Qt\6.11.0\mingw_64\bin",
    [int]$Jobs = 8
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$buildName = if ($RN) { "build_{0}" -f (Get-Date -Format "yyyyMMddHHmm") } else { "build_default" }
$finalRoot = Join-Path $repoRoot ("dist\{0}" -f $buildName)
$tempRoot = Join-Path $repoRoot ("dist\.tmp_{0}" -f $buildName)
$qtPrefix = (Resolve-Path (Join-Path $QtBin "..")).Path
$windeployqt = Join-Path $QtBin "windeployqt.exe"
$qtVersionRoot = (Resolve-Path (Join-Path $qtPrefix "..")).Path
$qtInstallRoot = (Resolve-Path (Join-Path $qtVersionRoot "..")).Path
 # Prefer a repo-local prebuilt OpenSSL tree; fall back to system OpenSSL if not found
 $repoPrebuilt1 = Join-Path $repoRoot 'Lib\openssl-prebuilt\mingw-w64-x86_64-openssl-3.6.2-2-any\mingw64'
 $repoPrebuilt2 = Join-Path $repoRoot 'Lib\openssl-prebuilt\mingw64'
 $repoPrebuilt3 = Join-Path $repoRoot 'Lib\openssl-prebuilt'
 if (Test-Path $repoPrebuilt1) {
     $Env:OPENSSL_ROOT_DIR = $repoPrebuilt1
 } elseif (Test-Path $repoPrebuilt2) {
     $Env:OPENSSL_ROOT_DIR = $repoPrebuilt2
 } elseif (Test-Path $repoPrebuilt3) {
     $mingw = Join-Path $repoPrebuilt3 'mingw64'
     if (Test-Path $mingw) { $Env:OPENSSL_ROOT_DIR = $mingw } else { $Env:OPENSSL_ROOT_DIR = $repoPrebuilt3 }
 } else {
     Write-Host 'Warning: no repo-local OpenSSL prebuilt found; relying on system OpenSSL'
 }

$mingwToolsRoot = Join-Path $qtInstallRoot "Tools"
$mingwToolsBin = $null
if (Test-Path $mingwToolsRoot) {
    $candidate = Get-ChildItem -Path $mingwToolsRoot -Directory -Filter "mingw*_64" |
        Sort-Object Name -Descending |
        Select-Object -First 1
    if ($candidate) {
        $candidateBin = Join-Path $candidate.FullName "bin"
        if (Test-Path $candidateBin) {
            $mingwToolsBin = $candidateBin
        }
    }
}

if ($mingwToolsBin) {
    $env:PATH = "$mingwToolsBin;$QtBin;$env:PATH"
} else {
    $env:PATH = "$QtBin;$env:PATH"
}

$cmakeExe = (Get-Command cmake -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -First 1)
if (-not $cmakeExe) {
    $fallbackCmake = "D:\ProgramFile\CMake\bin\cmake.exe"
    if (Test-Path $fallbackCmake) {
        $cmakeExe = $fallbackCmake
    }
}
if (-not $cmakeExe) {
    throw "cmake.exe not found. Install CMake or add it to PATH."
}

$mingwMakeExe = $null
if ($mingwToolsBin) {
    $candidateMake = Join-Path $mingwToolsBin "mingw32-make.exe"
    if (Test-Path $candidateMake) {
        $mingwMakeExe = $candidateMake
    }
}

if (-not (Test-Path $windeployqt)) {
    throw "windeployqt.exe not found in $QtBin"
}

function Remove-IfExists {
    param([string]$PathValue)
    if (Test-Path $PathValue) {
        try {
            Remove-Item -Path $PathValue -Recurse -Force -ErrorAction Stop
            Write-Host "Removed: $PathValue"
        } catch {
            Write-Warning "Failed to remove $PathValue : $_"
        }
    }
}

function Invoke-ProjectBuild {
    param(
        [Parameter(Mandatory = $true)][string]$ProjectName,
        [Parameter(Mandatory = $true)][string]$SourceDir,
        [Parameter(Mandatory = $true)][string]$BuildDir,
        [Parameter(Mandatory = $true)][string]$InstallDir
    )

    $cmakeList = Join-Path $SourceDir "CMakeLists.txt"
    if (-not (Test-Path $cmakeList)) {
        Write-Warning "$ProjectName skipped: CMakeLists.txt not found."
        return
    }

    New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null
    New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null

    $cmakeArgs = @(
        "-S", $SourceDir,
        "-B", $BuildDir,
        "-G", "MinGW Makefiles",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_PREFIX_PATH=$qtPrefix",
        "-DCMAKE_CXX_FLAGS=-Werror"
    )
    if ($mingwMakeExe) {
        $cmakeArgs += "-DCMAKE_MAKE_PROGRAM=$mingwMakeExe"
    }

    & $cmakeExe @cmakeArgs

    & $cmakeExe --build $BuildDir --config Release --parallel $Jobs
    & $cmakeExe --install $BuildDir --config Release --prefix $InstallDir

    $exe = Get-ChildItem -Path $InstallDir -Filter "*.exe" -Recurse | Select-Object -First 1
    if ($null -eq $exe) {
        throw "$ProjectName build finished but exe not found under $InstallDir"
    }

    & $windeployqt --release --no-translations --compiler-runtime $exe.FullName

    # Ensure OpenSSL runtime DLLs (libcrypto/libssl) are copied alongside the exe
    if ($Env:OPENSSL_ROOT_DIR) {
        $opensslRoot = $Env:OPENSSL_ROOT_DIR
        if (-not [System.IO.Path]::IsPathRooted($opensslRoot)) { $opensslRoot = Join-Path $repoRoot $opensslRoot }
        $opensslBinCandidate = Join-Path $opensslRoot "bin"
        if (Test-Path $opensslBinCandidate) { $opensslBin = $opensslBinCandidate } else { $opensslBin = $opensslRoot }
        if (Test-Path $opensslBin) {
            $dlls = Get-ChildItem -Path $opensslBin -Filter "*.dll" -File -ErrorAction SilentlyContinue |
                    Where-Object { $_.Name -match 'libcrypto|libssl|ssleay32|libcrypto-|libssl-' }
            $targetDir = Split-Path -Parent $exe.FullName
            foreach ($dll in $dlls) {
                try {
                    Copy-Item -Path $dll.FullName -Destination $targetDir -Force -ErrorAction Stop
                    Write-Host "Copied OpenSSL DLL: $($dll.Name) -> $targetDir"
                } catch {
                    Write-Warning "Failed to copy $($dll.Name): $_"
                }
            }
        }
    }

    Get-ChildItem -Path $InstallDir -Recurse -Include "*.obj","*.o","*.ilk","*.pdb","CMakeCache.txt","cmake_install.cmake" `
        -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
}

Remove-IfExists -PathValue $finalRoot
Remove-IfExists -PathValue $tempRoot

New-Item -ItemType Directory -Path $finalRoot -Force | Out-Null
New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null

Invoke-ProjectBuild `
    -ProjectName "Teacher" `
    -SourceDir (Join-Path $repoRoot "Teacher") `
    -BuildDir (Join-Path $tempRoot "Teacher") `
    -InstallDir (Join-Path $finalRoot "Teacher")

Invoke-ProjectBuild `
    -ProjectName "Student" `
    -SourceDir (Join-Path $repoRoot "Student") `
    -BuildDir (Join-Path $tempRoot "Student") `
    -InstallDir (Join-Path $finalRoot "Student")

Remove-IfExists -PathValue $tempRoot

Write-Host "Build completed: $finalRoot"
