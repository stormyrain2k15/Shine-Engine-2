$ErrorActionPreference = "Stop"

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here "ShineTw2012WorldManager.exe"
$config = Join-Path $here "ara2016-worldmanager.toml"

if (-not (Test-Path $exe)) {
    throw "ShineTw2012WorldManager.exe was not found beside this launcher."
}
if (-not (Test-Path $config)) {
    throw "ara2016-worldmanager.toml was not found beside this launcher."
}

Write-Host "Starting WorldManager with Ara 2016 client profile..."
Write-Host "  Config: $config"
Write-Host "  Character DB access: owned by Character Service"
Write-Host ""

Push-Location $here
try {
    & $exe $config
    exit $LASTEXITCODE
}
finally {
    Pop-Location
}
