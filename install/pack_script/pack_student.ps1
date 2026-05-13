<#
.SYNOPSIS
ClassLAN Student Installer Pack Script

.DESCRIPTION
Builds ClassLAN Student installer package using Qt Installer Framework.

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
$packagesDir = Join-Path $installDir "packages_student"
$outputDir = Join-Path $installDir "output"
$binaryCreator = Join-Path $IFWPath "bin\binarycreator.exe"
$licenseDir = Join-Path $installDir "license"

Write-Host "======================================"
Write-Host "ClassLAN Student Installer Pack Script"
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
    Write-Host "Please verify that dist/build_release contains Student folder"
    $confirmation = Read-Host "Continue with packaging? (Y/N)"
    if (-not ($confirmation -eq "Y" -or $confirmation -eq "y")) {
        Write-Host "Operation cancelled"
        exit 0
    }
} else {
    Write-Host "`n[Step 2/5] Skipping confirmation (Force mode)"
}

Write-Host "`n[Step 3/5] Copying Student build artifacts..."

$studentDataDir = Join-Path $packagesDir "com.classlan.student\data"
if (Test-Path $studentDataDir) {
    Remove-Item -Path $studentDataDir -Recurse -Force
}
New-Item -ItemType Directory -Path $studentDataDir | Out-Null

$studentSource = Join-Path $distDir "Student"
if (Test-Path $studentSource) {
    Write-Host "Copying Student files..."
    Copy-Item -Path "$studentSource\*" -Destination $studentDataDir -Recurse -Force
} else {
    Write-Error "Student build not found: $studentSource"
    exit 1
}

Write-Host "Files copied successfully!"

Write-Host "`n[Step 4/5] Copying license files..."

$studentMetaDir = Join-Path $packagesDir "com.classlan.student\meta"
if (Test-Path $licenseDir) {
    Write-Host "Copying license files to Student meta..."
    Copy-Item -Path "$licenseDir\*.txt" -Destination $studentMetaDir -Force
} else {
    Write-Warning "License directory not found: $licenseDir"
}

Write-Host "License files copied successfully!"

Write-Host "`n[Step 5/5] Building Student installer..."

if (-not (Test-Path $outputDir)) {
    New-Item -ItemType Directory -Path $outputDir | Out-Null
}

$installerPath = Join-Path $outputDir "ClassLAN_Student_Setup.exe"

Write-Host "Creating installer: $installerPath"
$arguments = @(
    "--offline-only",
    "-c", "config\student_config.xml",
    "-p", "packages_student",
    "ClassLAN_Student_Setup.exe"
)

try {
    Push-Location $installDir
    & $binaryCreator $arguments
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Installer build failed with exit code: $LASTEXITCODE"
        exit 1
    }
    Pop-Location

    if (Test-Path (Join-Path $installDir "ClassLAN_Student_Setup.exe")) {
        Move-Item -Path (Join-Path $installDir "ClassLAN_Student_Setup.exe") -Destination $installerPath -Force
    }
    Write-Host "`nInstaller build successful!"
    Write-Host "Installer path: $installerPath"
} catch {
    Pop-Location
    Write-Error "Installer build error: $_"
    exit 1
}

Write-Host "`n======================================"
Write-Host "Student packaging completed!"
Write-Host "======================================"
