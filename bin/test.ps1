[CmdletBinding()]
param(
    [string]$Config = "Release",
    [string]$TestArgs = ""
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..").Path
$buildDir = "$root\build"

& "$PSScriptRoot\build.ps1" -Config $Config

Write-Host "==> Running ctest..." -ForegroundColor Cyan
Push-Location $buildDir
try {
    $env:QT_QPA_PLATFORM = "offscreen"
    if ($TestArgs) {
        & ctest -C $Config --output-on-failure $TestArgs
    } else {
        & ctest -C $Config --output-on-failure
    }
} finally {
    Pop-Location
}
