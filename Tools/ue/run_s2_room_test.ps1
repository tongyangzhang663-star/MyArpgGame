# S2 满员（4+1）与房主进程强杀冒烟（无头多进程）
# 用法：powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'Tools/ue/run_s2_room_test.ps1' [-Mode Room|Kill|All] [-TimeoutSeconds 200]
param(
    [ValidateSet('Room', 'Kill', 'Busy', 'All')]
    [string]$Mode = 'All',
    [int]$TimeoutSeconds = 200
)
$ErrorActionPreference = 'Stop'
$Repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$UE = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Proj = Join-Path $Repo 'train.uproject'
$Map = '/Game/Dev/L_CombatGym'
$OutDir = Join-Path $Repo 'Saved\Tools'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

function Remove-IfExists([string]$f) { if (Test-Path $f) { Remove-Item -Force $f } }

function Cleanup-TestProfiles {
    $prof = Join-Path $Repo 'Saved\SaveGames\Profiles'
    foreach ($name in @('Test_S2R*', 'Test_S2K*')) {
        Get-ChildItem -Path $prof -Filter $name -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    }
}

function Start-Game([string[]]$ExtraArgs, [string]$LogPath) {
    $errPath = [System.IO.Path]::ChangeExtension($LogPath, '.err')
    Remove-IfExists $LogPath
    Remove-IfExists $errPath
    $args = @("`"$Proj`"", "`"$Map`"", '-game', '-nullrhi', '-unattended', '-nosplash', '-log', '-stdout', '-FullStdOutLogOutput', '-TrainAutoEnterPersonalWorld', '-TrainNoWorldMobs') + $ExtraArgs
    return Start-Process -FilePath $UE -ArgumentList $args -RedirectStandardOutput $LogPath -RedirectStandardError $errPath -PassThru -WindowStyle Hidden
}

function Read-Log([string]$LogPath) {
    if (Test-Path $LogPath) { return [string](Get-Content -Raw -ErrorAction SilentlyContinue $LogPath) }
    return ''
}

function Wait-LogMatch([string]$LogPath, [string]$Pattern, [int]$Seconds, $Proc = $null) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
        if ((Read-Log $LogPath) -match $Pattern) { return $true }
        if ($Proc -and $Proc.HasExited) { break }
    }
    return $false
}

function Wait-AllExit($Procs, [int]$Seconds) {
    $deadline = (Get-Date).AddSeconds($Seconds)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
        $alive = $false
        foreach ($p in $Procs) { if ($p -and -not $p.HasExited) { $alive = $true } }
        if (-not $alive) { return $true }
    }
    return $false
}

function Run-Room([int]$TimeoutSeconds) {
    $hostLog = Join-Path $OutDir 's2_room_host.log'
    $cLogs = @(
        (Join-Path $OutDir 's2_room_c1.log'),
        (Join-Path $OutDir 's2_room_c2.log'),
        (Join-Path $OutDir 's2_room_c3.log')
    )
    $c5Log = Join-Path $OutDir 's2_room_c5.log'
    foreach ($f in @($hostLog) + $cLogs + @($c5Log)) { Remove-IfExists $f }

    $procs = @()
    $c1 = $null; $c2 = $null; $c3 = $null; $c5 = $null
    try {
        $hostProc = Start-Game @('-ProfileId=Test_S2RH', '-TrainS2RoomRole=Host', '-TrainS2RoomAddress=127.0.0.1:7777') $hostLog
        $procs += $hostProc
        if (-not (Wait-LogMatch $hostLog 'HOST_LISTENING' 90 $hostProc)) {
            Write-Host 'ROOM: 未等到 HOST_LISTENING'
        }
        else {
            $c1 = Start-Game @('-ProfileId=Test_S2RC1', '-TrainS2RoomRole=Client', '-TrainS2RoomAddress=127.0.0.1:7777') $cLogs[0]
            $c2 = Start-Game @('-ProfileId=Test_S2RC2', '-TrainS2RoomRole=Client', '-TrainS2RoomAddress=127.0.0.1:7777') $cLogs[1]
            $c3 = Start-Game @('-ProfileId=Test_S2RC3', '-TrainS2RoomRole=Client', '-TrainS2RoomAddress=127.0.0.1:7777') $cLogs[2]
            $procs += @($c1, $c2, $c3)
            if (Wait-LogMatch $hostLog 'HOST_FULL_FOUR_OK' 90 $hostProc) {
                $c5 = Start-Game @('-ProfileId=Test_S2RC5', '-TrainS2RoomRole=Rejected', '-TrainS2RoomAddress=127.0.0.1:7777') $c5Log
                $procs += $c5
            }
            else {
                Write-Host 'ROOM: 未等到 4 人满员'
            }
        }
        if (-not (Wait-AllExit $procs $TimeoutSeconds)) { Write-Host 'ROOM: 等待退出超时' }
    }
    finally {
        foreach ($p in $procs) { if ($p -and -not $p.HasExited) { try { $p.Kill() } catch {} } }
    }

    $hostText = Read-Log $hostLog
    $ok = $true
    foreach ($pair in @(@('HOST', $hostLog), @('C1', $cLogs[0]), @('C2', $cLogs[1]), @('C3', $cLogs[2]), @('C5', $c5Log))) {
        $name = $pair[0]; $log = $pair[1]
        $txt = Read-Log $log
        $markers = [regex]::Matches($txt, '\[(S2RoomTest|TrainSession)\][^\r\n]*') | ForEach-Object { $_.Value } | Select-Object -Last 10
        Write-Host "----- ROOM $name ($log) -----"
        $markers | ForEach-Object { Write-Host $_ }
    }
    $hostPass = ($hostText -match 'HOST_FULL_FOUR_OK') -and ($hostText -match 'HOST_FULL_VALID_4_OK') -and ($hostText -match 'HOST_FULL_END_OK') -and ($hostText -match 'HOST RESULT: PASS')
    $c1Text = Read-Log $cLogs[0]; $c2Text = Read-Log $cLogs[1]; $c3Text = Read-Log $cLogs[2]
    $clientsOk = $true
    foreach ($t in @($c1Text, $c2Text, $c3Text)) {
        if (-not (($t -match 'CLIENT_FULL_JOINED_OK') -and ($t -match 'CLIENT_FULL_END_OK') -and ($t -match 'CLIENT RESULT: PASS'))) { $clientsOk = $false }
    }
    $c5Text = Read-Log $c5Log
    $c5Pass = ($c5Text -match 'CLIENT_FULL_REJECT_SEEN') -and ($c5Text -match 'CLIENT_FULL_REJECTED_OK') -and ($c5Text -match 'REJECTED RESULT: PASS')
    $roomPass = $hostPass -and $clientsOk -and $c5Pass
    Write-Host "===== ROOM TEST: $(if ($roomPass) { 'PASS' } else { 'FAIL' }) (host=$hostPass clients=$clientsOk rejected=$c5Pass) ====="
    return $roomPass
}

function Run-Kill([int]$TimeoutSeconds) {
    $hostLog = Join-Path $OutDir 's2_kill_host.log'
    $clientLog = Join-Path $OutDir 's2_kill_client.log'
    Remove-IfExists $hostLog
    Remove-IfExists $clientLog
    $procs = @()
    $hostProc = $null; $clientProc = $null
    try {
        $hostProc = Start-Game @('-ProfileId=Test_S2KH', '-TrainS2RoomRole=HostKill', '-TrainS2RoomAddress=127.0.0.1:7777') $hostLog
        $procs += $hostProc
        if (Wait-LogMatch $hostLog 'HOST_LISTENING' 90 $hostProc) {
            $clientProc = Start-Game @('-ProfileId=Test_S2KC1', '-TrainS2RoomRole=ClientKill', '-TrainS2RoomAddress=127.0.0.1:7777') $clientLog
            $procs += $clientProc
            if ((Wait-LogMatch $hostLog 'HOST_KILL_READY' 90 $hostProc) -and (Wait-LogMatch $clientLog 'CLIENT_KILL_JOINED' 90 $hostProc)) {
                Write-Host 'KILL: 强杀房主进程'
                try { $hostProc.Kill() } catch {}
                $clientExited = Wait-AllExit @($clientProc) 30
                if (-not $clientExited) { Write-Host 'KILL: 客户端未在 30s 内退出' }
            }
            else {
                Write-Host 'KILL: 客户端未加入房主世界'
            }
        }
        else {
            Write-Host 'KILL: 未等到 HOST_LISTENING'
        }
    }
    finally {
        foreach ($p in $procs) { if ($p -and -not $p.HasExited) { try { $p.Kill() } catch {} } }
    }

    $clientText = Read-Log $clientLog
    $markers = [regex]::Matches($clientText, '\[(S2RoomTest|TrainSession)\][^\r\n]*') | ForEach-Object { $_.Value } | Select-Object -Last 15
    Write-Host "----- KILL CLIENT ($clientLog) -----"
    $markers | ForEach-Object { Write-Host $_ }
    $killPass = ($clientText -match 'CLIENT_KILL_JOINED') -and ($clientText -match 'CLIENT_KILL_FAILURE_SEEN') -and ($clientText -match 'CLIENT_KILL_END_OK') -and ($clientText -match 'CLIENTKILL RESULT: PASS')
    Write-Host "===== KILL TEST: $(if ($killPass) { 'PASS' } else { 'FAIL' }) ====="
    return $killPass
}

function Run-Busy([int]$TimeoutSeconds) {
    $log = Join-Path $OutDir 's2_busy_host.log'
    Remove-IfExists $log
    $listener = $null
    $proc = $null
    try {
        $listener = New-Object System.Net.Sockets.TcpListener([System.Net.IPAddress]::Any, 7777)
        $listener.ExclusiveAddressUse = $true
        $listener.Start()
        Write-Host 'BUSY: 已占用 7777 端口'
        $proc = Start-Game @('-ProfileId=Test_S2HB', '-TrainS2RoomRole=HostBusy') $log
        $seen = Wait-LogMatch $log 'HOSTBUSY_OK' 90 $proc
        if ($seen) { [void](Wait-AllExit @($proc) 20) }
        else { Write-Host 'BUSY: 未等到 HOSTBUSY_OK' }
    }
    finally {
        if ($listener) { try { $listener.Stop() } catch {} }
        if ($proc -and -not $proc.HasExited) { try { $proc.Kill() } catch {} }
    }
    $text = Read-Log $log
    $markers = [regex]::Matches($text, '\[(S2RoomTest|TrainSession)\][^\r\n]*') | ForEach-Object { $_.Value } | Select-Object -Last 15
    Write-Host "----- BUSY HOST ($log) -----"
    $markers | ForEach-Object { Write-Host $_ }
    $busyPass = ($text -match 'HOSTBUSY_OK') -and ($text -match 'HOSTBUSY RESULT: PASS')
    Write-Host "===== BUSY TEST: $(if ($busyPass) { 'PASS' } else { 'FAIL' }) ====="
    return $busyPass
}

Cleanup-TestProfiles
$ok = $true
if ($Mode -eq 'Room' -or $Mode -eq 'All') { $ok = (Run-Room $TimeoutSeconds) -and $ok }
if ($Mode -eq 'Kill' -or $Mode -eq 'All') { $ok = (Run-Kill $TimeoutSeconds) -and $ok }
if ($Mode -eq 'Busy' -or $Mode -eq 'All') { $ok = (Run-Busy $TimeoutSeconds) -and $ok }
Cleanup-TestProfiles
if ($ok) { exit 0 } else { exit 1 }
