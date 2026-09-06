$ErrorActionPreference = "Stop"

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here "ShineTw2012GameLog.exe"
$config = Join-Path $here "tw2012-gamelog.toml"

if (-not (Test-Path $exe)) {
    throw "ShineTw2012GameLog.exe was not found beside this launcher."
}
if (-not (Test-Path $config)) {
    throw "tw2012-gamelog.toml was not found beside this launcher."
}

Write-Host "Starting Shine TW2012 GameLog shim..."
Write-Host "  Config: $config"
Write-Host "  Scope: retail WM/Zone S2S handshake + heartbeat + capture"
Write-Host ""

Push-Location $here
try {
    & $exe $config
    exit $LASTEXITCODE
}
finally {
    Pop-Location
}
