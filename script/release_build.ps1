param(
    [switch]$RN,
    [string]$QtBin = "D:\Qt\6.11.0\mingw_64\bin",
    [int]$Jobs = 8
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$buildName = if ($RN) { "build_release_{0}" -f (Get-Date -Format "yyyyMMddHHmm") } else { "build_release" }
$finalRoot = Join-Path $repoRoot ("dist\{0}" -f $buildName)
$tempRoot = Join-Path $repoRoot ("dist\.tmp_{0}" -f $buildName)
$qtPrefix = (Resolve-Path (Join-Path $QtBin "..")).Path
$windeployqt = Join-Path $QtBin "windeployqt.exe"
$qtVersionRoot = (Resolve-Path (Join-Path $qtPrefix "..")).Path
$qtInstallRoot = (Resolve-Path (Join-Path $qtVersionRoot "..")).Path
$Env:OPENSSL_ROOT_DIR = "Lib\openssl-prebuilt\mingw-w64-x86_64-openssl-3.6.2-2-any\mingw64"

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
        "-DENABLE_DEBUG_LOG=OFF",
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

    # Copy libvncserver DLLs
    $libvncDir = Join-Path $repoRoot "Lib\libvncserver-prebuilt"
    if (Test-Path $libvncDir) {
        $candidates = Get-ChildItem -Path $libvncDir -Directory -ErrorAction SilentlyContinue
        foreach ($cand in $candidates) {
            $mingwDir = Join-Path $cand.FullName "mingw64"
            $libvncBin = Join-Path $mingwDir "bin"
            if (Test-Path $libvncBin) {
                $targetDir = Split-Path -Parent $exe.FullName
                # Copy appropriate DLLs based on project
                if ($ProjectName -eq "Teacher") {
                    $vncDlls = @('libvncserver.dll', 'libvncclient.dll')
                } else {
                    $vncDlls = @('libvncclient.dll')
                }
                foreach ($dll in $vncDlls) {
                    $srcDll = Join-Path $libvncBin $dll
                    if (Test-Path $srcDll) {
                        try {
                            Copy-Item -Path $srcDll -Destination $targetDir -Force -ErrorAction Stop
                            Write-Host "Copied libvncserver DLL: $dll -> $targetDir"
                        } catch {
                            Write-Warning "Failed to copy ${dll}: $_"
                        }
                    }
                }
                break
            }

            # Copy libvncserver dependencies (libjpeg, libpng, gnutls)
            $dependenceDir = Join-Path $libvncDir "dependence"
            if (Test-Path $dependenceDir) {
                $depCandidates = Get-ChildItem -Path $dependenceDir -Directory -ErrorAction SilentlyContinue
                foreach ($depCand in $depCandidates) {
                    $mingwDir = Join-Path $depCand.FullName "mingw64"
                    $depBin = Join-Path $mingwDir "bin"
                    if (Test-Path $depBin) {
                        $depDlls = @('libjpeg-8.dll', 'libpng16-16.dll', 'libturbojpeg.dll', 
                                     'libgnutls-30.dll', 'libgnutls-openssl-27.dll', 'libgnutlsxx-30.dll',
                                     'libbrotlicommon.dll', 'libbrotlidec.dll', 'libbrotlienc.dll',
                                     'libgcrypt-20.dll', 'libp11-kit-0.dll', 'liblzo2-2.dll',
                                     'libffi-8.dll', 'libnettle-8.dll', 'libhogweed-6.dll',
                                     'libtasn1-6.dll', 'libunistring-5.dll', 'libgmp-10.dll',
                                     'libidn2-0.dll', 'libzstd.dll', 'libintl-8.dll',
                                     'libwinpthread-1.dll', 'zlib1.dll', 'libgpg-error-0.dll', 'libiconv-2.dll')
                        foreach ($dll in $depDlls) {
                            $srcDll = Join-Path $depBin $dll
                            if (Test-Path $srcDll) {
                                try {
                                Copy-Item -Path $srcDll -Destination $targetDir -Force -ErrorAction Stop
                                Write-Host "Copied libvncserver dependency: $dll -> $targetDir"
                            } catch {
                                Write-Warning "Failed to copy ${dll}: $_"
                            }
                            }
                        }
                    }
                    # Copy p11-kit-trust.dll from lib\pkcs11 directory
                    $libPkcs11Dir = Join-Path $mingwDir "lib\pkcs11"
                    if (Test-Path $libPkcs11Dir) {
                        $p11TrustDll = Join-Path $libPkcs11Dir "p11-kit-trust.dll"
                        if (Test-Path $p11TrustDll) {
                            try {
                                Copy-Item -Path $p11TrustDll -Destination $targetDir -Force -ErrorAction Stop
                                Write-Host "Copied p11-kit-trust.dll -> $targetDir"
                            } catch {
                                Write-Warning "Failed to copy p11-kit-trust.dll: $_"
                            }
                        }
                    }
                }
                
                # Copy libwinpthread-1.dll - prioritize updated version from libvncserver dependence
                $winpthreadDll = Join-Path $targetDir "libwinpthread-1.dll"
                $updatedWinpthread = Join-Path $dependenceDir "libwinpthread\mingw64\bin\libwinpthread-1.dll"
                if (Test-Path $updatedWinpthread) {
                    try {
                        Copy-Item -Path $updatedWinpthread -Destination $targetDir -Force -ErrorAction Stop
                        Write-Host "Copied updated libwinpthread-1.dll from libvncserver dependence -> $targetDir"
                    } catch {
                        Write-Warning "Failed to copy updated libwinpthread-1.dll: $_"
                    }
                } elseif (-not (Test-Path $winpthreadDll)) {
                    $qtMinGWDll = "D:\Qt\Tools\mingw1310_64\bin\libwinpthread-1.dll"
                    if (Test-Path $qtMinGWDll) {
                        try {
                            Copy-Item -Path $qtMinGWDll -Destination $targetDir -Force -ErrorAction Stop
                            Write-Host "Copied libwinpthread-1.dll from Qt MinGW -> $targetDir"
                        } catch {
                            Write-Warning "Failed to copy libwinpthread-1.dll: $_"
                        }
                    }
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

Write-Host "Release build completed: $finalRoot"