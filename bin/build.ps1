[CmdletBinding()]
param(
    [string]$Config = "Release",
    [string]$Generator = ""
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..").Path
$buildDir = "$root\build"

# Check if CMake is in PATH, otherwise check standard MSYS2 UCRT64 or Visual Studio
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    if (Test-Path "C:\msys64\ucrt64\bin\cmake.exe") {
        Write-Host "Adding C:\msys64\ucrt64\bin to PATH..." -ForegroundColor Cyan
        $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
    } elseif (Test-Path "C:\msys64\mingw64\bin\cmake.exe") {
        Write-Host "Adding C:\msys64\mingw64\bin to PATH..." -ForegroundColor Cyan
        $env:PATH = "C:\msys64\mingw64\bin;" + $env:PATH
    }
}

$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
if (-not $cmakeCmd) {
    Write-Error "CMake could not be found. Please ensure CMake or MSYS2 (UCRT64) is installed and available in PATH."
}

# Auto-detect generator if not specified
if (-not $Generator) {
    if (Get-Command ninja -ErrorAction SilentlyContinue) {
        $Generator = "Ninja"
    }
}

$cmakeArgs = @("-S", $root, "-B", $buildDir, "-DCMAKE_BUILD_TYPE=$Config")
if ($Generator) {
    $cmakeArgs += @("-G", $Generator)
}

Write-Host "==> Configuring CMake ($Config, Generator: $(if ($Generator) { $Generator } else { 'Default' }))..." -ForegroundColor Cyan
& cmake @cmakeArgs

Write-Host "==> Building target ($Config)..." -ForegroundColor Cyan
& cmake --build $buildDir --config $Config --parallel
