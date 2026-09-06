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

Write-Host "Starting the known-healthy CN2012 world-0 Zone topology..."
Write-Host "  Zone 4 starts first and seeds the MoePromise Instance Dungeon catalog."
Write-Host "  Zones 3, 0, 2, 1 then join in the ordering seen in the healthy WM log."
Write-Host "  Five Zone processes x four WM sessions = the healthy 20/200 WM session state."
Write-Host ""

Start-RetailZone 4
Start-Sleep -Seconds 2

foreach ($zone in @(3, 0, 2, 1)) {
    Start-RetailZone $zone
    Start-Sleep -Milliseconds 250
}

Write-Host ""
Write-Host "Known-healthy five-Zone topology launched. Zone 5 config remains packaged for separate oracle work."
