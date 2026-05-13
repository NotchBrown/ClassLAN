<#
.SYNOPSIS
ClassLAN Full Installer Pack Script

.DESCRIPTION
Builds both ClassLAN Teacher and Student installer packages.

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
$teacherPackagesDir = Join-Path $installDir "packages_teacher"
$studentPackagesDir = Join-Path $installDir "packages_student"
$outputDir = Join-Path $installDir "output"
$binaryCreator = Join-Path $IFWPath "bin\binarycreator.exe"
$licenseDir = Join-Path $installDir "license"

Write-Host "======================================"
Write-Host "ClassLAN Full Installer Pack Script"
Write-Host "======================================"
Write-Host "Repo Root: $repoRoot"
Write-Host "IFW Path: $IFWPath"
Write-Host "======================================"

if (-not (Test-Path $binaryCreator)) {
    Write-Error "Qt Installer Framework not found at: $binaryCreator"
    exit 1
}

if (-not $SkipBuild) {
    Write-Host "`n[Step 1/6] Running Release build..."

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
    Write-Host "`n[Step 1/6] Skipping build step"
}

if (-not $Force) {
    Write-Host "`n[Step 2/6] Build completed, waiting for confirmation..."
    Write-Host "Please verify that dist/build_release contains Teacher and Student folders"
    $confirmation = Read-Host "Continue with packaging? (Y/N)"
    if (-not ($confirmation -eq "Y" -or $confirmation -eq "y")) {
        Write-Host "Operation cancelled"
        exit 0
    }
} else {
    Write-Host "`n[Step 2/6] Skipping confirmation (Force mode)"
}

Write-Host "`n[Step 3/6] Copying build artifacts..."

$teacherDataDir = Join-Path $teacherPackagesDir "com.classlan.teacher\data"
if (Test-Path $teacherDataDir) {
    Remove-Item -Path $teacherDataDir -Recurse -Force
}
New-Item -ItemType Directory -Path $teacherDataDir | Out-Null

$studentDataDir = Join-Path $studentPackagesDir "com.classlan.student\data"
if (Test-Path $studentDataDir) {
    Remove-Item -Path $studentDataDir -Recurse -Force
}
New-Item -ItemType Directory -Path $studentDataDir | Out-Null

$teacherSource = Join-Path $distDir "Teacher"
if (Test-Path $teacherSource) {
    Write-Host "Copying Teacher files..."
    Copy-Item -Path "$teacherSource\*" -Destination $teacherDataDir -Recurse -Force
} else {
    Write-Error "Teacher build not found: $teacherSource"
    exit 1
}

$studentSource = Join-Path $distDir "Student"
if (Test-Path $studentSource) {
    Write-Host "Copying Student files..."
    Copy-Item -Path "$studentSource\*" -Destination $studentDataDir -Recurse -Force
} else {
    Write-Error "Student build not found: $studentSource"
    exit 1
}

Write-Host "Files copied successfully!"

Write-Host "`n[Step 4/6] Copying license files..."

$teacherMetaDir = Join-Path $teacherPackagesDir "com.classlan.teacher\meta"
$studentMetaDir = Join-Path $studentPackagesDir "com.classlan.student\meta"

if (Test-Path $licenseDir) {
    Write-Host "Copying license files to Teacher meta..."
    Copy-Item -Path "$licenseDir\*.txt" -Destination $teacherMetaDir -Force
    
    Write-Host "Copying license files to Student meta..."
    Copy-Item -Path "$licenseDir\*.txt" -Destination $studentMetaDir -Force
} else {
    Write-Warning "License directory not found: $licenseDir"
}

Write-Host "License files copied successfully!"

Write-Host "`n[Step 5/6] Building Teacher installer..."

if (-not (Test-Path $outputDir)) {
    New-Item -ItemType Directory -Path $outputDir | Out-Null
}

$teacherInstallerPath = Join-Path $outputDir "ClassLAN_Teacher_Setup.exe"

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
        Write-Error "Teacher installer build failed with exit code: $LASTEXITCODE"
        exit 1
    }
    Pop-Location

    if (Test-Path (Join-Path $installDir "ClassLAN_Teacher_Setup.exe")) {
        Move-Item -Path (Join-Path $installDir "ClassLAN_Teacher_Setup.exe") -Destination $teacherInstallerPath -Force
    }
    Write-Host "Teacher installer build successful!"
} catch {
    Pop-Location
    Write-Error "Teacher installer build error: $_"
    exit 1
}

Write-Host "`n[Step 6/6] Building Student installer..."

$studentInstallerPath = Join-Path $outputDir "ClassLAN_Student_Setup.exe"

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
        Write-Error "Student installer build failed with exit code: $LASTEXITCODE"
        exit 1
    }
    Pop-Location

    if (Test-Path (Join-Path $installDir "ClassLAN_Student_Setup.exe")) {
        Move-Item -Path (Join-Path $installDir "ClassLAN_Student_Setup.exe") -Destination $studentInstallerPath -Force
    }
    Write-Host "Student installer build successful!"
} catch {
    Pop-Location
    Write-Error "Student installer build error: $_"
    exit 1
}

Write-Host "`n======================================"
Write-Host "Full packaging completed!"
Write-Host "======================================"
Write-Host "Teacher installer: $teacherInstallerPath"
Write-Host "Student installer: $studentInstallerPath"
Write-Host "======================================"
