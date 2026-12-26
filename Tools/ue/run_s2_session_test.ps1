# S2 会话多进程冒烟：1 房主 + 1 客户端（无头）
# 用法：powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'Tools/ue/run_s2_session_test.ps1'
param(
    [int]$TimeoutSeconds = 200
)
$ErrorActionPreference = 'Stop'
$Repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$UE = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Proj = Join-Path $Repo 'train.uproject'
$Map = '/Game/Dev/L_CombatGym'
$OutDir = Join-Path $Repo 'Saved\Tools'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$HostLog = Join-Path $OutDir 's2_session_host.log'
$ClientLog = Join-Path $OutDir 's2_session_client.log'
$HostErr = Join-Path $OutDir 's2_session_host.err'
$ClientErr = Join-Path $OutDir 's2_session_client.err'
foreach ($f in @($HostLog, $ClientLog, $HostErr, $ClientErr)) { if (Test-Path $f) { Remove-Item -Force $f } }

function Cleanup-TestProfiles {
    $prof = Join-Path $Repo 'Saved\SaveGames\Profiles'
    foreach ($name in @('Test_S2Host', 'Test_S2Client')) {
        Get-ChildItem -Path $prof -Filter "$name*" -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    }
}
Cleanup-TestProfiles

$CommonArgs = @(
    "`"$Proj`"",
    "`"$Map`"",
    '-game', '-nullrhi', '-unattended', '-nosplash', '-log', '-stdout', '-FullStdOutLogOutput',
    '-TrainAutoEnterPersonalWorld', '-TrainNoWorldMobs'
)

$HostArgs = $CommonArgs + @('-ProfileId=Test_S2Host', '-TrainS2SessionRole=Host', '-TrainS2SessionAddress=127.0.0.1:7777')
$ClientArgs = $CommonArgs + @('-ProfileId=Test_S2Client', '-TrainS2SessionRole=Client', '-TrainS2SessionAddress=127.0.0.1:7777')

$HostProc = Start-Process -FilePath $UE -ArgumentList $HostArgs -RedirectStandardOutput $HostLog -RedirectStandardError $HostErr -PassThru -WindowStyle Hidden
$ClientProc = $null
$Deadline = (Get-Date).AddSeconds($TimeoutSeconds)
$ClientStarted = $false

try {
    # 等房主开始监听（日志出现 HOST_LISTEN_OK），再启动客户端
    while ((Get-Date) -lt $Deadline) {
        Start-Sleep -Milliseconds 500
        if (Test-Path $HostLog) {
            $txt = Get-Content -Raw -ErrorAction SilentlyContinue $HostLog
            if ($txt -match 'HOST_LISTEN_OK') { break }
            if ($txt -match 'HOST RESULT: FAIL') { break }
        }
        if ($HostProc.HasExited) { break }
    }
    if (-not $ClientStarted -and (Test-Path $HostLog) -and ((Get-Content -Raw -ErrorAction SilentlyContinue $HostLog) -match 'HOST_LISTEN_OK')) {
        $ClientProc = Start-Process -FilePath $UE -ArgumentList $ClientArgs -RedirectStandardOutput $ClientLog -RedirectStandardError $ClientErr -PassThru -WindowStyle Hidden
        $ClientStarted = $true
    }

    # 等待双方退出或超时
    while ((Get-Date) -lt $Deadline) {
        Start-Sleep -Milliseconds 500
        $hostDone = $HostProc.HasExited
        $clientDone = (-not $ClientStarted) -or ($ClientProc -and $ClientProc.HasExited)
        if ($hostDone -and $clientDone) { break }
    }
}
finally {
    foreach ($p in @($HostProc, $ClientProc)) {
        if ($p -and -not $p.HasExited) {
            try { $p.Kill() } catch {}
        }
    }
}

$hostText = if (Test-Path $HostLog) { Get-Content -Raw -ErrorAction SilentlyContinue $HostLog } else { '' }
$clientText = if (Test-Path $ClientLog) { Get-Content -Raw -ErrorAction SilentlyContinue $ClientLog } else { '' }

Write-Host "----- HOST log markers -----"
([regex]::Matches($hostText, '\[S2SessionTest\][^\r\n]*') | ForEach-Object { $_.Value }) | Select-Object -Last 30 | ForEach-Object { Write-Host $_ }
Write-Host "----- CLIENT log markers -----"
([regex]::Matches($clientText, '\[S2SessionTest\][^\r\n]*') | ForEach-Object { $_.Value }) | Select-Object -Last 30 | ForEach-Object { Write-Host $_ }

$hostPass = ($hostText -match 'HOST RESULT: PASS') -and ($hostText -match 'HOST_END_OK')
$clientPass = ($clientText -match 'CLIENT RESULT: PASS') -and ($clientText -match 'CLIENT_END_OK') -and ($clientText -match 'CLIENT_KICK_OK') -and ($clientText -match 'CLIENT_REJOIN_OK')
$clientStartedOk = $ClientStarted
Cleanup-TestProfiles

if ($hostPass -and $clientPass -and $clientStartedOk) {
    Write-Host '===== S2 SESSION TEST: PASS ====='
    exit 0
} else {
    Write-Host "===== S2 SESSION TEST: FAIL (hostPass=$hostPass clientPass=$clientPass clientStarted=$clientStartedOk) ====="
    Write-Host "Logs: $HostLog $ClientLog"
    exit 1
}
