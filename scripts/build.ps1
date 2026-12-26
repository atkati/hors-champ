param(
    [ValidateSet('Release','Debug')][string]$Config = 'Release'
)

# Construit Hors-champ et ses tests. Script ASCII pur (regle R-01).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build'
Push-Location $root
try {
    & cmake -S $root -B $buildDir -A x64 -DBUILD_TESTING=ON
    if ($LASTEXITCODE -ne 0) { throw "Echec de la configuration CMake." }

    & cmake --build $buildDir --config $Config --parallel
    if ($LASTEXITCODE -ne 0) { throw "Echec de la compilation." }

    Write-Host ("Executable : " + (Join-Path $buildDir ($Config + '\HorsChamp.exe')))
} finally {
    Pop-Location
}
