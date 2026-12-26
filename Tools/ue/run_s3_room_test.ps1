# S3 联机冒烟（房主 + 虚影申请/接受/拒绝/超时 + AI 自动补满/自动移除 + 进度归属），无头多进程
# 用法：powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'Tools/ue/run_s3_room_test.ps1' [-TimeoutSeconds 300]
param(
    [int]$TimeoutSeconds = 300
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
    Get-ChildItem -Path $prof -Filter 'Test_S3R*' -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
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

function Show-Markers([string]$Name, [string]$LogPath) {
    $text = Read-Log $LogPath
    Write-Host "----- S3 ROOM $Name ($LogPath) -----"
    [regex]::Matches($text, '\[(S3RoomTest|TrainSession|TrainCompanion)\][^\r\n]*') | ForEach-Object { $_.Value } | Select-Object -Last 20 | ForEach-Object { Write-Host $_ }
}

Cleanup-TestState
$hostLog = Join-Path $OutDir 's3_room_host.log'
$accLog = Join-Path $OutDir 's3_room_accepted.log'
$rejLog = Join-Path $OutDir 's3_room_rejected.log'
$tmoLog = Join-Path $OutDir 's3_room_timedout.log'
foreach ($f in @($hostLog, $accLog, $rejLog, $tmoLog)) { Remove-IfExists $f }

$procs = @()
$hostProc = $null; $accProc = $null; $rejProc = $null; $tmoProc = $null
try {
    $hostProc = Start-Game @('-ProfileId=Test_S3RH', '-TrainS3RoomRole=Host', '-TrainS3RoomAddress=127.0.0.1:7777') $hostLog
    $procs += $hostProc
    if (Wait-LogMatch $hostLog 'HOST_AI_FILLED_OK' 120 $hostProc) {
        $accProc = Start-Game @('-ProfileId=Test_S3RC1', '-TrainS3RoomRole=Accepted', '-TrainS3RoomAddress=127.0.0.1:7777') $accLog
        $procs += $accProc
        if (Wait-LogMatch $hostLog 'HOST_ACCEPTED_OK' 120 $hostProc) {
            if (Wait-LogMatch $hostLog 'HOST_PROGRESS_OK' 120 $hostProc) {
                $rejProc = Start-Game @('-ProfileId=Test_S3RC2', '-TrainS3RoomRole=Rejected', '-TrainS3RoomAddress=127.0.0.1:7777') $rejLog
                $procs += $rejProc
                if (Wait-LogMatch $hostLog 'HOST_REJECTED_OK' 120 $hostProc) {
                    $tmoProc = Start-Game @('-ProfileId=Test_S3RC3', '-TrainS3RoomRole=TimedOut', '-TrainS3RoomAddress=127.0.0.1:7777') $tmoLog
                    $procs += $tmoProc
                    Write-Host ("S3 ROOM: launched timedout pid=$($tmoProc.Id) at " + (Get-Date -Format 'HH:mm:ss') + " procs=" + (($procs | ForEach-Object { "$($_.Id):$($_.HasExited)" }) -join ','))
                }
                else { Write-Host 'S3 ROOM: 未等到 HOST_REJECTED_OK' }
            }
            else { Write-Host 'S3 ROOM: 未等到 HOST_PROGRESS_OK' }
        }
        else { Write-Host 'S3 ROOM: 未等到 HOST_ACCEPTED_OK' }
    }
    else { Write-Host 'S3 ROOM: 未等到 HOST_AI_FILLED_OK（或 HOST_LISTENING）' }

    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    Write-Host ("S3 ROOM: waiting until " + $deadline.ToString('HH:mm:ss'))
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 500
        $allExited = $true
        foreach ($q in $procs) { if ($q -and -not $q.HasExited) { $allExited = $false } }
        if ($allExited) { break }
    }
    if (-not $allExited) { Write-Host 'S3 ROOM: 等待退出超时' }
    Write-Host ("S3 ROOM: wait done at " + (Get-Date -Format 'HH:mm:ss') + " procs=" + (($procs | ForEach-Object { "$($_.Id):$($_.HasExited)" }) -join ','))
}
finally {
    foreach ($p in $procs) { if ($p -and -not $p.HasExited) { try { $p.Kill() } catch {} } }
}

foreach ($pair in @(@('HOST', $hostLog), @('ACCEPTED', $accLog), @('REJECTED', $rejLog), @('TIMEDOUT', $tmoLog))) {
    Show-Markers $pair[0] $pair[1]
}

$hostText = Read-Log $hostLog
$hostPass = ($hostText -match 'HOST_LISTENING') -and ($hostText -match 'HOST_AI_FILLED_OK') -and ($hostText -match 'HOST_ACCEPTED_OK') -and ($hostText -match 'HOST_PROGRESS_OK') -and ($hostText -match 'HOST_REJECTED_OK') -and ($hostText -match 'HOST_TIMEOUT_OK') -and ($hostText -match 'HOST_END_OK') -and ($hostText -match 'HOST RESULT: PASS')
$accText = Read-Log $accLog
$accPass = ($accText -match 'ACCEPT_CLIENT_APPLICANT_SEEN') -and ($accText -match 'ACCEPT_CLIENT_JOINED_OK') -and ($accText -match 'ACCEPT_CLIENT_PROGRESS_OK') -and ($accText -match 'ACCEPTED_END_OK') -and ($accText -match 'ACCEPTED RESULT: PASS')
$rejText = Read-Log $rejLog
$rejPass = ($rejText -match 'REJECT_CLIENT_APPLICANT_SEEN') -and ($rejText -match 'REJECT_CLIENT_OK') -and ($rejText -match 'REJECTED RESULT: PASS')
$tmoText = Read-Log $tmoLog
$tmoPass = ($tmoText -match 'TIMEOUT_CLIENT_APPLICANT_SEEN') -and ($tmoText -match 'TIMEOUT_CLIENT_OK') -and ($tmoText -match 'TIMEDOUT RESULT: PASS')
$ok = $hostPass -and $accPass -and $rejPass -and $tmoPass
Write-Host "===== S3 ROOM TEST: $(if ($ok) { 'PASS' } else { 'FAIL' }) (host=$hostPass accepted=$accPass rejected=$rejPass timedout=$tmoPass) ====="

Cleanup-TestState
if ($ok) { exit 0 } else { exit 1 }
