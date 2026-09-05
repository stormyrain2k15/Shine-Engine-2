param(
    [string]$SqlServer = ".\SHINE",
    [string]$Database = "World00_Character",
    [string]$SqlUser = "SA",
    [string]$OdbcDriver = "ODBC Driver 18 for SQL Server"
)

$ErrorActionPreference = "Stop"

function ConvertTo-OdbcValue([string]$Value) {
    return "{" + $Value.Replace("}", "}}") + "}"
}

function Start-CharacterService([string]$Exe, [string]$Config, [string]$Here) {
    Write-Host "Starting Shine TW2012 Character Service..."
    Write-Host "  SQL Server: $SqlServer"
    Write-Host "  Database:   $Database"
    Write-Host "  SQL User:   $SqlUser"
    Write-Host "  Config:     $Config"
    Write-Host ""

    Push-Location $Here
    try {
        & $Exe $Config
        return $LASTEXITCODE
    }
    finally {
        Pop-Location
    }
}

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here "ShineTw2012CharacterService.exe"
$config = Join-Path $here "tw2012-character.toml"

if (-not (Test-Path $exe)) {
    throw "ShineTw2012CharacterService.exe was not found beside this launcher."
}
if (-not (Test-Path $config)) {
    throw "tw2012-character.toml was not found beside this launcher."
}

if ($env:SHINE_SQL_CONNECTION) {
    exit (Start-CharacterService $exe $config $here)
}

$securePassword = Read-Host "SQL password for $SqlUser on $SqlServer" -AsSecureString
$passwordPtr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($securePassword)
$plainPassword = $null

try {
    $plainPassword = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($passwordPtr)
    $env:SHINE_SQL_CONNECTION =
        "Driver=$(ConvertTo-OdbcValue $OdbcDriver);" +
        "Server=$(ConvertTo-OdbcValue $SqlServer);" +
        "Database=$(ConvertTo-OdbcValue $Database);" +
        "UID=$(ConvertTo-OdbcValue $SqlUser);" +
        "PWD=$(ConvertTo-OdbcValue $plainPassword);" +
        "Encrypt=No;TrustServerCertificate=Yes;"

    exit (Start-CharacterService $exe $config $here)
}
finally {
    if ($passwordPtr -ne [IntPtr]::Zero) {
        [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($passwordPtr)
    }
    $plainPassword = $null
    Remove-Item Env:SHINE_SQL_CONNECTION -ErrorAction SilentlyContinue
}
