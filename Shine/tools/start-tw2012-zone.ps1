$ErrorActionPreference = "Stop"

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here "ShineTw2012Zone.exe"
$config = Join-Path $here "tw2012-zone.toml"

if (-not (Test-Path $exe)) {
    throw "ShineTw2012Zone.exe was not found beside this launcher."
}
if (-not (Test-Path $config)) {
    throw "tw2012-zone.toml was not found beside this launcher."
}

Write-Host "Starting Shine TW2012 Zone Z1..."
Write-Host "  Config: $config"
Write-Host "  Scope: seed/cipher + first decrypted request"
Write-Host ""

Push-Location $here
try {
    & $exe $config
    exit $LASTEXITCODE
}
finally {
    Pop-Location
}
