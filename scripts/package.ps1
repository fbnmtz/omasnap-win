<#
.SYNOPSIS
    Packages omasnap-win into a portable standalone distribution.

.DESCRIPTION
    Collects the compiled omasnap executable, runs windeployqt to copy required Qt6
    runtime libraries, packages fonts, licenses, and optional Tesseract OCR tessdata,
    and optionally produces a ZIP archive ready for release.

.PARAMETER BuildDir
    The build directory containing the compiled binaries (default: "build").

.PARAMETER OutputDir
    The target directory where the portable package will be created (default: "dist\omasnap-win").

.PARAMETER Config
    Build configuration to package (Release or Debug; default: "Release").

.PARAMETER QtDir
    Optional path to Qt installation (e.g. C:\Qt\6.8.0\msvc2022_64).

.PARAMETER TessDataDir
    Optional path to directory containing *.traineddata (e.g. C:\Program Files\Tesseract-OCR\tessdata).

.PARAMETER Zip
    If specified, creates a ZIP archive of the packaged output.

.EXAMPLE
    .\scripts\package.ps1 -Config Release -Zip
#>

[CmdletBinding()]
param(
    [string]$BuildDir = "build",
    [string]$OutputDir = "dist\omasnap-win",
    [string]$Config = "Release",
    [string]$QtDir = "",
    [string]$TessDataDir = "",
    [switch]$Zip
)

$ErrorActionPreference = "Stop"

$repoRoot = (Resolve-Path "$PSScriptRoot\..").Path
Write-Host "==> Packaging omasnap-win from root: $repoRoot" -ForegroundColor Cyan

# 1. Locate the executable
$candidatePaths = @(
    "$repoRoot\$BuildDir\$Config\omasnap.exe",
    "$repoRoot\$BuildDir\omasnap.exe",
    "$repoRoot\$BuildDir\Release\omasnap.exe"
)

$exePath = $null
foreach ($p in $candidatePaths) {
    if (Test-Path $p) {
        $exePath = (Resolve-Path $p).Path
        break
    }
}

if (-not $exePath) {
    Write-Error "Could not find omasnap.exe in build directories. Looked in: $($candidatePaths -join ', ')"
}

Write-Host "Found executable: $exePath" -ForegroundColor Green

# 2. Setup output folder
$destDir = [System.IO.Path]::GetFullPath("$repoRoot\$OutputDir")
if (Test-Path $destDir) {
    Write-Host "Cleaning destination directory: $destDir"
    Remove-Item -Path $destDir -Recurse -Force
}
New-Item -ItemType Directory -Path $destDir -Force | Out-Null

# 3. Copy main executable
Copy-Item -Path $exePath -Destination "$destDir\omasnap.exe" -Force
Write-Host "Copied omasnap.exe -> $destDir"

# Copy stitch-replay if present
$replayPath = [System.IO.Path]::ChangeExtension($exePath.Replace("omasnap.exe", "stitch-replay.exe"), ".exe")
if (Test-Path $replayPath) {
    Copy-Item -Path $replayPath -Destination "$destDir\stitch-replay.exe" -Force
    Write-Host "Copied stitch-replay.exe -> $destDir"
}

# 4. Locate windeployqt
$windeployqt = $null
if ($QtDir) {
    $qtWindeploy = "$QtDir\bin\windeployqt.exe"
    if (Test-Path $qtWindeploy) {
        $windeployqt = $qtWindeploy
    }
}

if (-not $windeployqt) {
    $found = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($found) {
        $windeployqt = $found.Source
    }
}

# 5. Run windeployqt
if ($windeployqt) {
    Write-Host "Running windeployqt: $windeployqt" -ForegroundColor Cyan
    & $windeployqt "$destDir\omasnap.exe" `
        --no-translations `
        --compiler-runtime `
        --no-system-d3d-compiler `
        --no-opengl-sw
} else {
    Write-Warning "windeployqt.exe not found in PATH or QtDir. Qt runtime libraries must be copied manually."
}

# 6. Copy Licenses and Assets
$licensesDir = "$destDir\licenses"
New-Item -ItemType Directory -Path $licensesDir -Force | Out-Null

if (Test-Path "$repoRoot\assets\OFL.txt") {
    Copy-Item "$repoRoot\assets\OFL.txt" "$licensesDir\Neucha-OFL.txt" -Force
}
if (Test-Path "$repoRoot\assets\JetBrainsMono-OFL.txt") {
    Copy-Item "$repoRoot\assets\JetBrainsMono-OFL.txt" "$licensesDir\JetBrainsMono-OFL.txt" -Force
}
if (Test-Path "$repoRoot\assets\Inter-OFL.txt") {
    Copy-Item "$repoRoot\assets\Inter-OFL.txt" "$licensesDir\Inter-OFL.txt" -Force
}
if (Test-Path "$repoRoot\assets\Lucide-ISC.txt") {
    Copy-Item "$repoRoot\assets\Lucide-ISC.txt" "$licensesDir\Lucide-ISC.txt" -Force
}
if (Test-Path "$repoRoot\LICENSE") {
    Copy-Item "$repoRoot\LICENSE" "$licensesDir\LICENSE.txt" -Force
}
if (Test-Path "$repoRoot\omasnap.svg") {
    Copy-Item "$repoRoot\omasnap.svg" "$destDir\omasnap.svg" -Force
}

# 7. Setup tessdata directory for OCR
$destTessData = "$destDir\tessdata"
New-Item -ItemType Directory -Path $destTessData -Force | Out-Null

if ($TessDataDir -and (Test-Path $TessDataDir)) {
    Write-Host "Copying tessdata from $TessDataDir"
    Get-ChildItem -Path $TessDataDir -Filter "*.traineddata" | ForEach-Object {
        Copy-Item -Path $_.FullName -Destination $destTessData -Force
    }
} else {
    # Check standard install path
    $stdTess = "C:\Program Files\Tesseract-OCR\tessdata"
    if (Test-Path $stdTess) {
        Write-Host "Copying standard tessdata from $stdTess"
        Get-ChildItem -Path $stdTess -Filter "*.traineddata" | ForEach-Object {
            Copy-Item -Path $_.FullName -Destination $destTessData -Force
        }
    } else {
        $readmeTess = @"
To enable native OCR text recognition in omasnap-win:
1. Download traineddata language models (e.g. eng.traineddata, por.traineddata) from:
   https://github.com/tesseract-ocr/tessdata_fast
2. Place the *.traineddata files directly into this directory (tessdata/).
3. Alternatively, install Tesseract for Windows, and omasnap-win will detect it automatically.
"@
        Set-Content -Path "$destTessData\README.txt" -Value $readmeTess -Encoding UTF8
    }
}

# 8. Create sample configuration file
$sampleIni = @"
# omasnap configuration file
# Place in %APPDATA%\omasnap\omasnap.conf or alongside omasnap.exe

[output]
# Screenshot save directory (defaults to Pictures\Screenshots if empty)
# directory = C:\Users\Username\Pictures\Screenshots

# Filename pattern (%Y: year, %m: month, %d: day, %H: hour, %M: min, %S: sec, %a: app name)
# filename = %Y-%m-%d_%H-%M-%S_%a.png

[editor]
# Start editor in a floating window rather than fullscreen overlay
# mode = window

[palette]
# Custom color palette (hex codes separated by comma)
# colors = #ff5555,#50fa7b,#f1fa8c,#bd93f9,#ff79c6,#8be9fd
"@
Set-Content -Path "$destDir\omasnap.conf.example" -Value $sampleIni -Encoding UTF8

# 9. Create ZIP archive if requested
if ($Zip) {
    $zipPath = "$repoRoot\dist\omasnap-win-x64.zip"
    if (Test-Path $zipPath) {
        Remove-Item -Path $zipPath -Force
    }
    Write-Host "Creating ZIP archive: $zipPath" -ForegroundColor Cyan
    Compress-Archive -Path "$destDir\*" -DestinationPath $zipPath -CompressionLevel Optimal
    Write-Host "Archive created: $zipPath" -ForegroundColor Green
}

Write-Host "==> Packaging complete! Output available at: $destDir" -ForegroundColor Green
