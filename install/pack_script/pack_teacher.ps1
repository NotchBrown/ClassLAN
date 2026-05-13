<#
.SYNOPSIS
ClassLAN Teacher Installer Pack Script

.DESCRIPTION
Builds ClassLAN Teacher installer package using Qt Installer Framework.

.PARAMETER IFWPath
Qt Installer Framework path
Default: D:\Qt\Tools\QtInstallerFramework\4.11

.PARAMETER SkipBuild
Skip build step

.PARAMETER Force
Skip confirmation prompt (-y)
#>

param(
    [string]$IFWPath = "D:\Qt\Tools\QtInstallerFramework\4.11",
    [switch]$SkipBuild,
    [switch]$Force
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot | Split-Path -Parent
$buildScript = Join-Path $repoRoot "script\release_build.ps1"
$distDir = Join-Path $repoRoot "dist\build_release"
$installDir = Join-Path $repoRoot "install"
$packagesDir = Join-Path $installDir "packages_teacher"
$outputDir = Join-Path $installDir "output"
$binaryCreator = Join-Path $IFWPath "bin\binarycreator.exe"
$licenseDir = Join-Path $installDir "license"

Write-Host "======================================"
Write-Host "ClassLAN Teacher Installer Pack Script"
Write-Host "======================================"
Write-Host "Repo Root: $repoRoot"
Write-Host "IFW Path: $IFWPath"
Write-Host "======================================"

if (-not (Test-Path $binaryCreator)) {
    Write-Error "Qt Installer Framework not found at: $binaryCreator"
    exit 1
}

if (-not $SkipBuild) {
    Write-Host "`n[Step 1/5] Running Release build..."

    if (-not (Test-Path $buildScript)) {
        Write-Error "Build script not found: $buildScript"
        exit 1
    }

    try {
        & $buildScript
        if ($LASTEXITCODE -ne 0) {
            Write-Error "Release build failed with exit code: $LASTEXITCODE"
            exit 1
        }
        Write-Host "Release build successful!"
    } catch {
        Write-Error "Build error: $_"
        exit 1
    }
} else {
    Write-Host "`n[Step 1/5] Skipping build step"
}

if (-not $Force) {
    Write-Host "`n[Step 2/5] Build completed, waiting for confirmation..."
    Write-Host "Please verify that dist/build_release contains Teacher folder"
    $confirmation = Read-Host "Continue with packaging? (Y/N)"
    if (-not ($confirmation -eq "Y" -or $confirmation -eq "y")) {
        Write-Host "Operation cancelled"
        exit 0
    }
} else {
    Write-Host "`n[Step 2/5] Skipping confirmation (Force mode)"
}

Write-Host "`n[Step 3/5] Copying Teacher build artifacts..."

$teacherDataDir = Join-Path $packagesDir "com.classlan.teacher\data"
if (Test-Path $teacherDataDir) {
    Remove-Item -Path $teacherDataDir -Recurse -Force
}
New-Item -ItemType Directory -Path $teacherDataDir | Out-Null

$teacherSource = Join-Path $distDir "Teacher"
if (Test-Path $teacherSource) {
    Write-Host "Copying Teacher files..."
    Copy-Item -Path "$teacherSource\*" -Destination $teacherDataDir -Recurse -Force
} else {
    Write-Error "Teacher build not found: $teacherSource"
    exit 1
}

Write-Host "Files copied successfully!"

Write-Host "`n[Step 4/5] Copying license files..."

$teacherMetaDir = Join-Path $packagesDir "com.classlan.teacher\meta"
if (Test-Path $licenseDir) {
    Write-Host "Copying license files to Teacher meta..."
    Copy-Item -Path "$licenseDir\*.txt" -Destination $teacherMetaDir -Force
} else {
    Write-Warning "License directory not found: $licenseDir"
}

Write-Host "License files copied successfully!"

Write-Host "`n[Step 5/5] Building Teacher installer..."

if (-not (Test-Path $outputDir)) {
    New-Item -ItemType Directory -Path $outputDir | Out-Null
}

$installerPath = Join-Path $outputDir "ClassLAN_Teacher_Setup.exe"

Write-Host "Creating installer: $installerPath"
$arguments = @(
    "--offline-only",
    "-c", "config\teacher_config.xml",
    "-p", "packages_teacher",
    "ClassLAN_Teacher_Setup.exe"
)

try {
    Push-Location $installDir
    & $binaryCreator $arguments
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Installer build failed with exit code: $LASTEXITCODE"
        exit 1
    }
    Pop-Location

    if (Test-Path (Join-Path $installDir "ClassLAN_Teacher_Setup.exe")) {
        Move-Item -Path (Join-Path $installDir "ClassLAN_Teacher_Setup.exe") -Destination $installerPath -Force
    }
    Write-Host "`nInstaller build successful!"
    Write-Host "Installer path: $installerPath"
} catch {
    Pop-Location
    Write-Error "Installer build error: $_"
    exit 1
}

Write-Host "`n======================================"
Write-Host "Teacher packaging completed!"
Write-Host "======================================"
