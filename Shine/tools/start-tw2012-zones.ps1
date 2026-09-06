$ErrorActionPreference = "Stop"

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here "ShineTw2012Zone.exe"

if (-not (Test-Path $exe)) {
    throw "ShineTw2012Zone.exe was not found beside this launcher."
}

function Start-RetailZone([int]$zone) {
    $config = Join-Path $here ("tw2012-zone-{0}.toml" -f $zone)
    if (-not (Test-Path $config)) {
        throw "Missing Zone $zone config: $config"
    }

    $process = Start-Process -FilePath $exe -ArgumentList @($config) -WorkingDirectory $here -PassThru
    Write-Host ("Started TW2012 Zone {0} PID={1} config={2}" -f $zone, $process.Id, $config)
}

Write-Host "Starting CN2012 retail world-0 Zone topology..."
Write-Host "  Zone 0 seeds the MoePromise Instance Dungeon catalog first."
Write-Host "  Remaining Zones start after the bootstrap window, matching the healthy WM ordering."
Write-Host ""

Start-RetailZone 0
Start-Sleep -Seconds 2

foreach ($zone in 1..5) {
    Start-RetailZone $zone
    Start-Sleep -Milliseconds 250
}

Write-Host ""
Write-Host "All six Zone processes launched. Each process maintains four WM S2S sessions."
