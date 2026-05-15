param(
    [switch]$RN,
    [string]$QtBin = "D:\Qt\6.11.0\mingw_64\bin",
    [int]$Jobs = 8
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$buildName = if ($RN) { "build_debug_{0}" -f (Get-Date -Format "yyyyMMddHHmm") } else { "build_debug" }
$finalRoot = Join-Path $repoRoot ("dist\{0}" -f $buildName)
$tempRoot = Join-Path $repoRoot ("dist\.tmp_{0}" -f $buildName)
$qtPrefix = (Resolve-Path (Join-Path $QtBin "..")).Path
$windeployqt = Join-Path $QtBin "windeployqt.exe"
$qtVersionRoot = (Resolve-Path (Join-Path $qtPrefix "..")).Path
$qtInstallRoot = (Resolve-Path (Join-Path $qtVersionRoot "..")).Path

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

# Auto-detect prebuilt OpenSSL in the repository and set OPENSSL_ROOT_DIR and PATH.
# This allows CMake to find the bundled OpenSSL under Lib\openssl-prebuilt automatically.
if (-not $env:OPENSSL_ROOT_DIR) {
    $prebuiltDir = Join-Path $repoRoot "Lib\openssl-prebuilt"
    if (Test-Path $prebuiltDir) {
        $candidates = Get-ChildItem -Path $prebuiltDir -Directory -ErrorAction SilentlyContinue
        foreach ($cand in $candidates) {
            $mingwDir = Join-Path $cand.FullName "mingw64"
            if (Test-Path $mingwDir) {
                $env:OPENSSL_ROOT_DIR = (Resolve-Path $mingwDir).Path
                Write-Host "Auto-detected OPENSSL_ROOT_DIR: $env:OPENSSL_ROOT_DIR"
                break
            }
        }
    }
}

if ($env:OPENSSL_ROOT_DIR) {
    $opensslBin = Join-Path $env:OPENSSL_ROOT_DIR "bin"
    if (Test-Path $opensslBin) {
        $env:PATH = "$opensslBin;$env:PATH"
    }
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
        "-DCMAKE_BUILD_TYPE=Debug",
        "-DCMAKE_PREFIX_PATH=$qtPrefix",
        "-DENABLE_DEBUG_LOG=ON",
        "-DCMAKE_CXX_FLAGS=-Werror"
    )
    if ($mingwMakeExe) {
        $cmakeArgs += "-DCMAKE_MAKE_PROGRAM=$mingwMakeExe"
    }

    # If OPENSSL_ROOT_DIR was auto-detected or provided in the environment, pass it to CMake.
    if ($env:OPENSSL_ROOT_DIR) {
        $cmakeArgs += "-DOPENSSL_ROOT_DIR=$env:OPENSSL_ROOT_DIR"
    }

    & $cmakeExe @cmakeArgs

    & $cmakeExe --build $BuildDir --config Debug --parallel $Jobs
    & $cmakeExe --install $BuildDir --config Debug --prefix $InstallDir

    $exe = Get-ChildItem -Path $InstallDir -Filter "*.exe" -Recurse | Select-Object -First 1
    if ($null -eq $exe) {
        throw "$ProjectName build finished but exe not found under $InstallDir"
    }

    Write-Host "Running windeployqt for $($exe.FullName)"
    
    # Check if Qt debug libraries are available
    $hasDebugLibs = Test-Path (Join-Path $QtBin "Qt6Cored.dll")
    $exeDir = Split-Path -Parent $exe.FullName

    if ($hasDebugLibs) {
        Write-Host "Debug Qt libraries found, using windeployqt --debug"
        try {
            & $windeployqt --debug --no-translations --compiler-runtime $exe.FullName
        } catch {
            Write-Warning "windeployqt failed: $_. Falling back to release libraries."
            $hasDebugLibs = $false
        }
    }

    # Fallback: copy release Qt libraries directly from Qt installation
    if (-not $hasDebugLibs) {
        Write-Host "Debug Qt libraries not found, copying release libraries from $QtBin"
        
        # Copy Qt DLLs
        $qtDlls = @(
            'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Widgets.dll', 'Qt6Network.dll',
            'Qt6Sql.dll', 'Qt6PrintSupport.dll', 'Qt6Svg.dll', 'Qt6Xml.dll'
        )
        foreach ($dll in $qtDlls) {
            $srcDll = Join-Path $QtBin $dll
            if (Test-Path $srcDll) {
                Copy-Item -Path $srcDll -Destination $exeDir -Force
                Write-Host "Copied $dll"
            }
        }

        # Copy plugin directories
        $qtPluginsDir = Join-Path $qtPrefix "plugins"
        $dirsToCopy = @('platforms', 'imageformats', 'iconengines', 'styles', 'sqldrivers', 'tls')
        foreach ($d in $dirsToCopy) {
            $src = Join-Path $qtPluginsDir $d
            if (Test-Path $src) {
                $dst = Join-Path $exeDir $d
                New-Item -ItemType Directory -Path $dst -Force | Out-Null
                Copy-Item -Path (Join-Path $src "*.dll") -Destination $dst -Force
                Write-Host "Copied $d plugins"
            }
        }

        # Copy libgcc and libstdc++ from MinGW
        if ($mingwToolsBin) {
            $mingwDlls = @('libgcc_s_seh-1.dll', 'libstdc++-6.dll', 'libwinpthread-1.dll')
            foreach ($dll in $mingwDlls) {
                $srcDll = Join-Path $mingwToolsBin $dll
                if (Test-Path $srcDll) {
                    Copy-Item -Path $srcDll -Destination $exeDir -Force
                    Write-Host "Copied $dll"
                }
            }
        }

        # Copy OpenSSL DLLs
        if ($env:OPENSSL_ROOT_DIR) {
            $opensslBin = Join-Path $env:OPENSSL_ROOT_DIR "bin"
            if (Test-Path $opensslBin) {
                $opensslDlls = Get-ChildItem -Path $opensslBin -Filter "*.dll"
                foreach ($dll in $opensslDlls) {
                    Copy-Item -Path $dll.FullName -Destination $exeDir -Force
                    Write-Host "Copied $($dll.Name)"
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
                    # Copy appropriate DLLs based on project
                    if ($ProjectName -eq "Teacher") {
                        $vncDlls = @('libvncserver.dll', 'libvncclient.dll')
                    } else {
                        $vncDlls = @('libvncclient.dll')
                    }
                    foreach ($dll in $vncDlls) {
                        $srcDll = Join-Path $libvncBin $dll
                        if (Test-Path $srcDll) {
                            Copy-Item -Path $srcDll -Destination $exeDir -Force
                            Write-Host "Copied $dll"
                        }
                    }
                    break
                }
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
                                Copy-Item -Path $srcDll -Destination $exeDir -Force
                                Write-Host "Copied $dll"
                            }
                        }
                    }
                    # Copy p11-kit-trust.dll from lib\pkcs11 directory
                    $libPkcs11Dir = Join-Path $mingwDir "lib\pkcs11"
                    if (Test-Path $libPkcs11Dir) {
                        $p11TrustDll = Join-Path $libPkcs11Dir "p11-kit-trust.dll"
                        if (Test-Path $p11TrustDll) {
                            Copy-Item -Path $p11TrustDll -Destination $exeDir -Force
                            Write-Host "Copied p11-kit-trust.dll"
                        }
                    }
                }
                
                # Copy libwinpthread-1.dll - prioritize updated version from libvncserver dependence
                $winpthreadDll = Join-Path $exeDir "libwinpthread-1.dll"
                $updatedWinpthread = Join-Path $dependenceDir "libwinpthread\mingw64\bin\libwinpthread-1.dll"
                if (Test-Path $updatedWinpthread) {
                    Copy-Item -Path $updatedWinpthread -Destination $exeDir -Force
                    Write-Host "Copied updated libwinpthread-1.dll from libvncserver dependence"
                } elseif (-not (Test-Path $winpthreadDll)) {
                    $qtMinGWDll = "D:\Qt\Tools\mingw1310_64\bin\libwinpthread-1.dll"
                    if (Test-Path $qtMinGWDll) {
                        Copy-Item -Path $qtMinGWDll -Destination $exeDir -Force
                        Write-Host "Copied libwinpthread-1.dll from Qt MinGW"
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

Write-Host "Debug build completed: $finalRoot"
