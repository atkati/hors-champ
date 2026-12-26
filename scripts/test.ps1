param(
    [ValidateSet('Release','Debug')][string]$Config = 'Release',
    [switch]$SkipBuild
)

# Compile puis execute toute la suite CTest. Script ASCII pur (regle R-01).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build'
Push-Location $root
try {
    if (-not $SkipBuild) {
        & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'build.ps1') -Config $Config
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    & ctest --test-dir $buildDir -C $Config --output-on-failure
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
