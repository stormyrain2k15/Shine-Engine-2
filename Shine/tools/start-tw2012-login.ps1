param(
    [string]$SqlServer = ".\SHINE",
    [string]$Database = "Account",
    [string]$SqlUser = "SA",
    [string]$OdbcDriver = "ODBC Driver 18 for SQL Server"
)

$ErrorActionPreference = "Stop"

function ConvertTo-OdbcValue([string]$Value) {
    return "{" + $Value.Replace("}", "}}") + "}"
}

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$exe = Join-Path $here "ShineTw2012Login.exe"
$config = Join-Path $here "tw2012-login.toml"

if (-not (Test-Path $exe)) {
    throw "ShineTw2012Login.exe was not found beside this launcher."
}
if (-not (Test-Path $config)) {
    throw "tw2012-login.toml was not found beside this launcher."
}

$securePassword = Read-Host "SQL password for $SqlUser on $SqlServer" -AsSecureString
$passwordPtr = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($securePassword)

try {
    $plainPassword = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($passwordPtr)
    $env:SHINE_SQL_CONNECTION =
        "Driver=$(ConvertTo-OdbcValue $OdbcDriver);" +
        "Server=$(ConvertTo-OdbcValue $SqlServer);" +
        "Database=$(ConvertTo-OdbcValue $Database);" +
        "UID=$(ConvertTo-OdbcValue $SqlUser);" +
        "PWD=$(ConvertTo-OdbcValue $plainPassword);" +
        "Encrypt=No;TrustServerCertificate=Yes;"

    Write-Host "Starting Shine TW2012 Login..."
    Write-Host "  SQL Server: $SqlServer"
    Write-Host "  Database:   $Database"
    Write-Host "  SQL User:   $SqlUser"
    Write-Host "  Config:     $config"
    Write-Host ""

    Push-Location $here
    try {
        & $exe $config
        exit $LASTEXITCODE
    }
    finally {
        Pop-Location
    }
}
finally {
    if ($passwordPtr -ne [IntPtr]::Zero) {
        [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($passwordPtr)
    }
    $plainPassword = $null
    Remove-Item Env:SHINE_SQL_CONNECTION -ErrorAction SilentlyContinue
}
