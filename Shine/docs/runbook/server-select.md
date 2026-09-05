# TW2012 Login → Server Select runbook

Milestone 1 stops when the Taiwan 2012 retail client renders its native Server Select window while connected to Shine.

## Placement

`ShineTw2012Login.exe` is a server-side executable. Do not copy it into the Fiesta client directory.

For the packaged M1 build, keep these files together in one server folder:

```text
ShineTw2012Login.exe
tw2012-login.toml
start-tw2012-login.cmd
start-tw2012-login.ps1
server-select.md
```

## Configure

`tw2012-login.toml` is ready for the localhost test: `127.0.0.1:9010`, World ID `0`, name `Sweet Alliance`, status `2`. The supplied CN 2012 Account database contains `dbo.usp_User_loginGame`; if the compatibility procedure `dbo.usp_User_loginGame_US` is installed instead, change only `login_procedure`.

Database credentials are never stored in the repository or config file.

## Run — easiest path

Double-click:

```text
start-tw2012-login.cmd
```

The launcher uses local named SQL instance `.\SHINE`, database `Account`, SQL user `SA`, and ODBC Driver 18 by default. It securely prompts for the SQL password at runtime and starts the Login server with `tw2012-login.toml`.

If any of those values differ, launch the PowerShell script explicitly, for example:

```powershell
.\start-tw2012-login.ps1 -SqlServer '.\SHINE' -Database 'Account' -SqlUser 'SA'
```

To bypass the launcher entirely, set `SHINE_SQL_CONNECTION` yourself and run:

```powershell
.\ShineTw2012Login.exe .\tw2012-login.toml
```

Then launch the localhost-patched Taiwan 2012 client through the existing BAT account flow. The proven account fields are separate values: username `test`, password/serial `test`.

Expected progression:

```text
TCP connect
SEED_ACK
client startup packets
TW_LOGIN_REQ
SQL account accepted
LOGIN_ACK + World 0 / Sweet Alliance
native SERVER SELECT window
```

Unknown but well-framed opcodes are logged and ignored, matching the recovered Login emulator's permissive opcode dispatch. Malformed framing or a malformed 100-byte TW login payload closes only that client connection. Server-to-client packets remain plaintext; client-to-server opcode+payload bytes use the persistent 499-byte XOR state announced by SEED_ACK.

ODBC failures log only the failing operation, SQLSTATE, and native error code. Connection strings and passwords are not logged.

Do not begin WorldManager/Character implementation until the retail client visibly reaches Server Select against Shine.
