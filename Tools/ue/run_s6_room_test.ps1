# S6 联机击杀掉落与合成同步测试（房主 + 客户端 + 未入队旁观者），无头多进程
# 用法：powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'Tools/ue/run_s6_room_test.ps1' [-TimeoutSeconds 240]
param(
    [int]$TimeoutSeconds = 240
)
$ErrorActionPreference = 'Stop'
$Repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$UE = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Proj = Join-Path $Repo 'train.uproject'
$Map = '/Game/Dev/L_CombatGym'
$OutDir = Join-Path $Repo 'Saved\Tools'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

function Remove-IfExists([string]$f) { if (Test-Path $f) { Remove-Item -Force -Recurse -Path $f -ErrorAction SilentlyContinue } }

function Cleanup-TestState {
    $prof = Join-Path $Repo 'Saved\SaveGames\Profiles'
    Get-ChildItem -Path $prof -Filter 'Test_S6*' -ErrorAction SilentlyContinue | Remove-Item -Force -Recurse -ErrorAction SilentlyContinue
    $teams = Join-Path $Repo 'Saved\SaveGames\Party\local_teams'
    if (Test-Path $teams) {
        Get-ChildItem -Path $teams -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName | ForEach-Object { Remove-Item -Force -Recurse $_ -ErrorAction SilentlyContinue }
    }
}

function Start-Game([string[]]$ExtraArgs, [string]$LogPath, [switch]$NoWorldMobs) {
    $errPath = [System.IO.Path]::ChangeExtension($LogPath, '.err')
    Remove-IfExists $LogPath
    Remove-IfExists $errPath
    $args = @("`"$Proj`"", "`"$Map`"", '-game', '-nullrhi', '-unattended', '-nosplash', '-log', '-stdout', '-FullStdOutLogOutput', '-TrainAutoEnterPersonalWorld') + $ExtraArgs
    if ($NoWorldMobs) { $args += '-TrainNoWorldMobs' }
    return Start-Process -FilePath $UE -ArgumentList $args -RedirectStandardOutput $LogPath -RedirectStandardError $errPath -PassThru -WindowStyle Hidden
}

function Read-Log([string]$LogPath) {
    if (Test-Path $LogPath) { return [string](Get-Content -Raw -Encoding UTF8 -ErrorAction SilentlyContinue $LogPath) }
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
    Write-Host "----- S6 ROOM $Name ($LogPath) -----"
    [regex]::Matches($text, '\[(S6RoomTest|TrainSession|TrainGrowth|TrainDrop|TrainDungeon)\][^\r\n]*') | ForEach-Object { $_.Value } | Select-Object -Last 50 | ForEach-Object { Write-Host $_ }
}

Cleanup-TestState
$hostLog = Join-Path $OutDir 's6_room_host.log'
$clientLog = Join-Path $OutDir 's6_room_client.log'
$obsLog = Join-Path $OutDir 's6_room_observer.log'
foreach ($f in @($hostLog, $clientLog, $obsLog)) { Remove-IfExists $f }

$procs = @()
$hostProc = $null; $clientProc = $null; $obsProc = $null
try {
    $hostProc = Start-Game @('-ProfileId=Test_S6RH', '-TrainS6RoomRole=Host', '-TrainS6RoomAddress=127.0.0.1:7777') $hostLog
    $procs += $hostProc
    if (Wait-LogMatch $hostLog 'HOST_LISTENING' 120 $hostProc) {
        $clientProc = Start-Game @('-ProfileId=Test_S6RC1', '-TrainS6RoomRole=Client', '-TrainS6RoomAddress=127.0.0.1:7777') $clientLog
        $procs += $clientProc
        $obsProc = Start-Game @('-ProfileId=Test_S6RO', '-TrainS6RoomRole=Observer', '-TrainS6RoomAddress=127.0.0.1:7777') $obsLog -NoWorldMobs
        $procs += $obsProc
        Write-Host ("S6 ROOM: launched client pid=$($clientProc.Id) observer pid=$($obsProc.Id) at " + (Get-Date -Format 'HH:mm:ss'))
    }
    else { Write-Host 'S6 ROOM: HOST_LISTENING not seen' }

    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    Write-Host ("S6 ROOM: waiting until " + $deadline.ToString('HH:mm:ss'))
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
        $allExited = $true
        foreach ($q in $procs) { if ($q -and -not $q.HasExited) { $allExited = $false } }
        if ($allExited) { break }
    }
    if (-not $allExited) { Write-Host 'S6 ROOM: wait timeout' }
    Write-Host ("S6 ROOM: wait done at " + (Get-Date -Format 'HH:mm:ss') + " procs=" + (($procs | ForEach-Object { "$($_.Id):$($_.HasExited)" }) -join ','))
}
finally {
    foreach ($p in $procs) { if ($p -and -not $p.HasExited) { try { $p.Kill() } catch {} } }
}

foreach ($pair in @(@('HOST', $hostLog), @('CLIENT', $clientLog), @('OBSERVER', $obsLog))) {
    Show-Markers $pair[0] $pair[1]
}

$hostText = Read-Log $hostLog
$hostPass = ($hostText -match 'HOST_PERSONAL_PREP_OK') -and ($hostText -match 'HOST_LISTENING') -and ($hostText -match 'HOST_CLIENT_JOINED_OK') `
    -and ($hostText -match 'HOST_MELEE_KILL_OK') -and ($hostText -match 'HOST_RANGED_KILL_OK') -and ($hostText -match 'HOST_DUP_SENT') `
    -and ($hostText -match 'HOST_DUP_CHECKED') -and ($hostText -match 'HOST_SYNTH_OK') -and ($hostText -match 'HOST_SYNC_OK') `
    -and ($hostText -match 'HOST RESULT: PASS') -and -not ($hostText -match '\[S6RoomTest\] HOST FAIL') `
    -and ($hostText -match '\[TrainDrop\] 击杀触发：Enemy=Mob_Melee 击杀者=Test_S6RH .*目标=2 本机结算=1 发包=1') `
    -and ($hostText -match '\[TrainDrop\] 击杀触发：Enemy=Mob_Ranged 击杀者=Test_S6RC1 .*目标=2 本机结算=1 发包=1')

$clientText = Read-Log $clientLog
$clientPass = ($clientText -match 'CLIENT_PERSONAL_SYNTH_OK') -and ($clientText -match 'CLIENT_JOINED_OK') `
    -and ($clientText -match 'CLIENT_DROP_MELEE_OK') -and ($clientText -match 'CLIENT_DROP_RANGED_OK') `
    -and ($clientText -match 'CLIENT_DUP_OK') -and ($clientText -match 'CLIENT_HOST_SYNTH_SUBMITTED') `
    -and ($clientText -match 'CLIENT_HOST_SYNTH_OK') -and ($clientText -match 'CLIENT_HOST_SYNTH_EQUIP_OK') `
    -and ($clientText -match 'CLIENT_SYNC_OK') -and ($clientText -match 'CLIENT RESULT: PASS') `
    -and -not ($clientText -match '\[S6RoomTest\] CLIENT FAIL') `
    -and ($clientText -match '\[TrainDrop\] 客户端应用：Profile=Test_S6RC1 Enemy=Mob_Melee ') `
    -and ($clientText -match '\[TrainDrop\] 客户端应用：Profile=Test_S6RC1 Enemy=Mob_Ranged ') `
    -and ($clientText -match '\[TrainDrop\] 客户端应用：Profile=Test_S6RC1 Enemy=Mob_Melee .*重复事件已忽略')

$obsText = Read-Log $obsLog
$obsPass = ($obsText -match 'OBSERVER_PERSONAL_OK') -and ($obsText -match 'OBSERVER_UNTOUCHED_OK') `
    -and ($obsText -match 'OBSERVER RESULT: PASS') -and -not ($obsText -match '\[S6RoomTest\] OBSERVER FAIL') `
    -and -not ($obsText -match '\[TrainDrop\]')

$ok = $hostPass -and $clientPass -and $obsPass
Write-Host "===== S6 ROOM TEST: $(if ($ok) { 'PASS' } else { 'FAIL' }) (host=$hostPass client=$clientPass observer=$obsPass) ====="

Cleanup-TestState
if ($ok) { exit 0 } else { exit 1 }
