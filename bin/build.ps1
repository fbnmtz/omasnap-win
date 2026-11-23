[CmdletBinding()]
param(
    [string]$Config = "Release",
    [string]$Generator = ""
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..").Path
$buildDir = "$root\build"

$cmakeArgs = @("-S", $root, "-B", $buildDir)
if ($Generator) {
    $cmakeArgs += @("-G", $Generator)
}

Write-Host "==> Configuring CMake ($Config)..." -ForegroundColor Cyan
& cmake @cmakeArgs

Write-Host "==> Building target ($Config)..." -ForegroundColor Cyan
& cmake --build $buildDir --config $Config --parallel
