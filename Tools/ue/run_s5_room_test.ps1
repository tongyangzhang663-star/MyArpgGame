# S5 联机养成同步测试（房主 + 客户端 + 副本开始后加入被拒），无头多进程
# 用法：powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'Tools/ue/run_s5_room_test.ps1' [-TimeoutSeconds 420]
param(
    [int]$TimeoutSeconds = 420
)
$ErrorActionPreference = 'Stop'
$Repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$UE = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Proj = Join-Path $Repo 'train.uproject'
$Map = '/Game/Dev/L_CombatGym'
$OutDir = Join-Path $Repo 'Saved\Tools'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

function Remove-IfExists([string]$f) { if (Test-Path $f) { Remove-Item -Force $f } }

function Cleanup-TestState {
    $prof = Join-Path $Repo 'Saved\SaveGames\Profiles'
    Get-ChildItem -Path $prof -Filter 'Test_S5R*' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    $teams = Join-Path $Repo 'Saved\SaveGames\Party\local_teams'
    if (Test-Path $teams) {
        Get-ChildItem -Path $teams -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName | ForEach-Object { Remove-Item -Force $_ -ErrorAction SilentlyContinue }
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

function Show-Markers([string]$Name, [string]$LogPath) {
    $text = Read-Log $LogPath
    Write-Host "----- S5 ROOM $Name ($LogPath) -----"
    [regex]::Matches($text, '\[(S5RoomTest|TrainSession|TrainGrowth|TrainDungeon)\][^\r\n]*') | ForEach-Object { $_.Value } | Select-Object -Last 40 | ForEach-Object { Write-Host $_ }
}

Cleanup-TestState
$hostLog = Join-Path $OutDir 's5_room_host.log'
$clientLog = Join-Path $OutDir 's5_room_client.log'
$rejLog = Join-Path $OutDir 's5_room_rejected.log'
foreach ($f in @($hostLog, $clientLog, $rejLog)) { Remove-IfExists $f }

$procs = @()
$hostProc = $null; $clientProc = $null; $rejProc = $null
try {
    $hostProc = Start-Game @('-ProfileId=Test_S5RH', '-TrainS5RoomRole=Host', '-TrainS5RoomAddress=127.0.0.1:7777') $hostLog
    $procs += $hostProc
    if (Wait-LogMatch $hostLog 'HOST_LISTENING' 120 $hostProc) {
        $clientProc = Start-Game @('-ProfileId=Test_S5RC1', '-TrainS5RoomRole=Client', '-TrainS5RoomAddress=127.0.0.1:7777') $clientLog
        $procs += $clientProc
        if (Wait-LogMatch $hostLog 'HOST_DUNGEON_ENTERED' 300 $hostProc) {
            $rejProc = Start-Game @('-ProfileId=Test_S5RO', '-TrainS5RoomRole=Rejected', '-TrainS5RoomAddress=127.0.0.1:7777') $rejLog
            $procs += $rejProc
            Write-Host ("S5 ROOM: launched rejected pid=$($rejProc.Id) at " + (Get-Date -Format 'HH:mm:ss'))
        }
        else { Write-Host 'S5 ROOM: HOST_DUNGEON_ENTERED not seen' }
    }
    else { Write-Host 'S5 ROOM: HOST_LISTENING not seen' }

    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    Write-Host ("S5 ROOM: waiting until " + $deadline.ToString('HH:mm:ss'))
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
        $allExited = $true
        foreach ($q in $procs) { if ($q -and -not $q.HasExited) { $allExited = $false } }
        if ($allExited) { break }
    }
    if (-not $allExited) { Write-Host 'S5 ROOM: wait timeout' }
    Write-Host ("S5 ROOM: wait done at " + (Get-Date -Format 'HH:mm:ss') + " procs=" + (($procs | ForEach-Object { "$($_.Id):$($_.HasExited)" }) -join ','))
}
finally {
    foreach ($p in $procs) { if ($p -and -not $p.HasExited) { try { $p.Kill() } catch {} } }
}

foreach ($pair in @(@('HOST', $hostLog), @('CLIENT', $clientLog), @('REJECTED', $rejLog))) {
    Show-Markers $pair[0] $pair[1]
}

$hostText = Read-Log $hostLog
$hostPass = ($hostText -match 'HOST_LISTENING') -and ($hostText -match 'HOST_CLIENT_JOINED_OK') -and ($hostText -match 'HOST_CLIENT_GROWTH_SYNCED') -and ($hostText -match 'HOST_DAMAGE_OK') -and ($hostText -match 'HOST_DUNGEON_ENTERED') -and ($hostText -match 'HOST_DUNGEON_READONLY_OK') -and ($hostText -match 'HOST RESULT: PASS')
$clientText = Read-Log $clientLog
$clientPass = ($clientText -match 'CLIENT_JOINED_OK') -and ($clientText -match 'CLIENT_GROWTH_OK') -and ($clientText -match 'CLIENT_DUNGEON_ENTERED') -and ($clientText -match 'CLIENT_DUNGEON_READONLY_OK') -and ($clientText -match 'CLIENT RESULT: PASS')
$rejText = Read-Log $rejLog
$rejPass = ($rejText -match 'REJECT_CLIENT_OK') -and ($rejText -match 'REJECTED RESULT: PASS')
$ok = $hostPass -and $clientPass -and $rejPass
Write-Host "===== S5 ROOM TEST: $(if ($ok) { 'PASS' } else { 'FAIL' }) (host=$hostPass client=$clientPass rejected=$rejPass) ====="

Cleanup-TestState
if ($ok) { exit 0 } else { exit 1 }
