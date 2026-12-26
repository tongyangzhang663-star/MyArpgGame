# Headless two-process network smoke test (listen server + ClientTravel client).
# Usage: powershell.exe -NoProfile -ExecutionPolicy Bypass -File Tools\ue\run_net_smoke.ps1
# Starts 2 UnrealEditor-Cmd -game -nullrhi processes. Each side calls RequestExitWithStatus.
# Timeout (170 s) kills only the processes started by this script.
# Exit code 0 requires both exit codes 0 and SERVER RESULT: PASS / CLIENT RESULT: PASS in the logs.
$ErrorActionPreference = 'Stop'

$ProjectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$ProjectFile = Join-Path $ProjectRoot 'train.uproject'
$EditorCmd = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$ToolsDir = Join-Path $ProjectRoot 'Saved\Tools'
New-Item -ItemType Directory -Force -Path $ToolsDir | Out-Null

$ServerLog = Join-Path $ToolsDir 'netsmoke_server.log'
$ClientLog = Join-Path $ToolsDir 'netsmoke_client.log'
foreach ($f in @($ServerLog, $ClientLog)) { if (Test-Path $f) { Remove-Item $f -Force } }

$ServerUrl = '/Game/Dev/L_CombatGym?game=/Script/train.TrainNetSmokeTestGameMode?listen'
$ClientUrl = '/Game/Dev/L_CombatGym?game=/Script/train.TrainNetSmokeTestClientGameMode'
$CommonArgs = @('-game', '-nullrhi', '-unattended', '-nosplash', '-log', '-stdout', '-FullStdOutLogOutput', '-TrainAutoEnterPersonalWorld', '-TrainNoWorldMobs', '-TrainS1NetSmoke')

function Start-TrainProcess {
    param([string]$Url, [string]$AbsLog)
    $argList = @($ProjectFile, $Url) + $CommonArgs + @("-abslog=$AbsLog")
    return Start-Process -FilePath $EditorCmd -ArgumentList $argList -PassThru -WindowStyle Hidden
}

function Read-LogShared {
    param([string]$Path)
    if (-not (Test-Path $Path)) { return '' }
    try {
        $fs = [System.IO.File]::Open($Path, 'Open', 'Read', 'ReadWrite')
        try {
            $sr = New-Object System.IO.StreamReader($fs, [System.Text.Encoding]::UTF8)
            return $sr.ReadToEnd()
        } finally { $fs.Dispose() }
    } catch { return '' }
}

$server = $null
$client = $null
try {
    Write-Host '[net-smoke] starting server ...'
    $server = Start-TrainProcess -Url $ServerUrl -AbsLog $ServerLog

    $waitServer = 60
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $listening = $false
    while ($sw.Elapsed.TotalSeconds -lt $waitServer) {
        if ($server.HasExited) { break }
        if ((Read-LogShared $ServerLog) -match 'IpNetDriver listening on port') { $listening = $true; break }
        Start-Sleep -Milliseconds 500
    }
    if (-not $listening) {
        Write-Host "[net-smoke] server did not report listening within ${waitServer}s (exited=$($server.HasExited))"
        throw 'server-not-listening'
    }
    Write-Host '[net-smoke] server listening, starting client ...'
    $client = Start-TrainProcess -Url $ClientUrl -AbsLog $ClientLog

    $timeoutSec = 170
    $sw.Restart()
    while ($sw.Elapsed.TotalSeconds -lt $timeoutSec) {
        if ($server.HasExited -and $client.HasExited) { break }
        Start-Sleep -Milliseconds 500
    }
    if (-not $server.HasExited) {
        Write-Host "[net-smoke] server timed out; stopping pid $($server.Id)"
        try { $server.Kill() } catch {}
    }
    if (-not $client.HasExited) {
        Write-Host "[net-smoke] client timed out; stopping pid $($client.Id)"
        try { $client.Kill() } catch {}
    }
    $null = $server.WaitForExit(15000)
    $null = $client.WaitForExit(15000)
    Start-Sleep -Milliseconds 500

    $serverCode = if ($server.HasExited) { $server.ExitCode } else { -1 }
    $clientCode = if ($client.HasExited) { $client.ExitCode } else { -1 }

    $serverText = Read-LogShared $ServerLog
    $clientText = Read-LogShared $ClientLog

    Write-Host ''
    Write-Host '===== [NetSmoke] log summary ====='
    foreach ($pair in @(@('server', $serverText), @('client', $clientText))) {
        Write-Host "--- $($pair[0]) ---"
        $lines = ($pair[1] -split "`r?`n") | Where-Object { $_ -match '\[NetSmoke\]|IpNetDriver listening on port|Join succeeded|Connection timeout|Failed to connect' }
        if ($lines) { $lines | Select-Object -Last 80 | ForEach-Object { Write-Host $_ } } else { Write-Host '(no matching lines)' }
    }
    Write-Host ''
    Write-Host "[net-smoke] server exit code = $serverCode"
    Write-Host "[net-smoke] client exit code = $clientCode"

    $serverPass = $serverText -match '\[NetSmoke\] SERVER RESULT: PASS'
    $clientPass = $clientText -match '\[NetSmoke\] CLIENT RESULT: PASS'
    $serverFail = $serverText -match '\[NetSmoke\] (Server FAIL|SERVER RESULT: FAIL)'
    $clientFail = $clientText -match '\[NetSmoke\] (Client FAIL|CLIENT RESULT: FAIL)'

    Write-Host "[net-smoke] server pass=$serverPass fail=$serverFail | client pass=$clientPass fail=$clientFail"
    if ($serverCode -eq 0 -and $clientCode -eq 0 -and $serverPass -and $clientPass -and -not $serverFail -and -not $clientFail) {
        Write-Host '[net-smoke] RESULT: PASS'
        exit 0
    }
    Write-Host '[net-smoke] RESULT: FAIL'
    exit 1
}
catch {
    Write-Host "[net-smoke] ERROR: $($_.Exception.Message)"
    if ($client -and -not $client.HasExited) { try { $client.Kill() } catch {} }
    if ($server -and -not $server.HasExited) { try { $server.Kill() } catch {} }
    exit 1
}
