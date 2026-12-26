# S6 regression: run S1-S5 unit / session / room scripts plus S6 unit and room tests and summarize PASS/FAIL.
$ErrorActionPreference = 'Continue'
$Repo = 'F:\UE_5.9\tutorial\train'
$UE = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Proj = Join-Path $Repo 'train.uproject'
$Map = '/Game/Dev/L_CombatGym'
$OutDir = Join-Path $Repo 'Saved\Tools'
$prof = Join-Path $Repo 'Saved\SaveGames\Profiles'

function Clean-Profiles([string]$Filter) {
    Get-ChildItem -Path $prof -Filter $Filter -ErrorAction SilentlyContinue | Remove-Item -Force -Recurse -ErrorAction SilentlyContinue
}

function Run-Direct([string]$Name, [string]$GameMode, [string]$ProfileId, [string]$LogPath) {
    Clean-Profiles "$ProfileId*"
    $url = "$Map`?game=/Script/train.$GameMode"
    $err = [System.IO.Path]::ChangeExtension($LogPath, '.err')
    if (Test-Path $LogPath) { Remove-Item -Force $LogPath -ErrorAction SilentlyContinue }
    $proc = Start-Process -FilePath $UE -ArgumentList @("`"$Proj`"", "`"$url`"", '-game', '-nullrhi', '-unattended', '-nosplash', '-log', '-stdout', '-FullStdOutLogOutput', '-TrainAutoEnterPersonalWorld', '-TrainNoWorldMobs', "-ProfileId=$ProfileId") -RedirectStandardOutput $LogPath -RedirectStandardError $err -PassThru -WindowStyle Hidden
    $deadline = (Get-Date).AddSeconds(240)
    while ((Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500; if ($proc.HasExited) { break } }
    if (-not $proc.HasExited) { try { $proc.Kill() } catch {} }
    $text = if (Test-Path $LogPath) { [string](Get-Content -Raw -ErrorAction SilentlyContinue $LogPath) } else { '' }
    $m = [regex]::Matches($text, 'RESULT: (PASS|FAIL) \(pass=(\d+) fail=(\d+)\)') | Select-Object -Last 1
    $line = if ($m.Success) { $m.Value } else { 'NO RESULT LINE' }
    Write-Host "$Name : $line  (exit=$($proc.ExitCode)) log=$LogPath"
    return [bool]($m.Success -and $m.Groups[1].Value -eq 'PASS')
}

function Run-Script([string]$Name, [string]$Script, [string]$LogPath) {
    $out = & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $Script *>&1
    $exit = $LASTEXITCODE
    $text = ($out | Out-String)
    Set-Content -Path $LogPath -Value $text -Encoding UTF8
    $tail = ($text -split "`r?`n" | Where-Object { $_ -match 'RESULT:|PASS|FAIL|=====' }) | Select-Object -Last 12
    Write-Host "=== $Name (exit=$exit) log=$LogPath ==="
    $tail | ForEach-Object { Write-Host $_ }
    return ($exit -eq 0)
}

$results = @()
function Add-Result([string]$Name, [bool]$Ok) {
    $script:results += [pscustomobject]@{ Name = $Name; Ok = $Ok }
}

Add-Result 's1_smoke' (Run-Direct 's1_smoke' 'TrainSmokeTestGameMode' 'Test_S6RegS1' (Join-Path $OutDir 's6reg_s1_smoke.log'))
Add-Result 's1_net' (Run-Script 's1_net' (Join-Path $Repo 'Tools\ue\run_net_smoke.ps1') (Join-Path $OutDir 's6reg_s1_net_console.log'))
Add-Result 's2_unit' (Run-Direct 's2_unit' 'TrainS2TestGameMode' 'Test_S6RegS2' (Join-Path $OutDir 's6reg_s2_unit.log'))
Add-Result 's2_session' (Run-Script 's2_session' (Join-Path $Repo 'Tools\ue\run_s2_session_test.ps1') (Join-Path $OutDir 's6reg_s2_session_console.log'))
Add-Result 's2_room' (Run-Script 's2_room' (Join-Path $Repo 'Tools\ue\run_s2_room_test.ps1') (Join-Path $OutDir 's6reg_s2_room_console.log'))
Add-Result 's3_unit' (Run-Direct 's3_unit' 'TrainS3TestGameMode' 'Test_S6RegS3' (Join-Path $OutDir 's6reg_s3_unit.log'))
Add-Result 's3_room' (Run-Script 's3_room' (Join-Path $Repo 'Tools\ue\run_s3_room_test.ps1') (Join-Path $OutDir 's6reg_s3_room_console.log'))
Add-Result 's4_unit' (Run-Script 's4_unit' (Join-Path $Repo 'Tools\ue\run_s4_unit_test.ps1') (Join-Path $OutDir 's6reg_s4_unit_console.log'))
Add-Result 's4_room' (Run-Script 's4_room' (Join-Path $Repo 'Tools\ue\run_s4_room_test.ps1') (Join-Path $OutDir 's6reg_s4_room_console.log'))
Add-Result 's5_unit' (Run-Script 's5_unit' (Join-Path $Repo 'Tools\ue\run_s5_unit_test.ps1') (Join-Path $OutDir 's6reg_s5_unit_console.log'))
Add-Result 's5_room' (Run-Script 's5_room' (Join-Path $Repo 'Tools\ue\run_s5_room_test.ps1') (Join-Path $OutDir 's6reg_s5_room_console.log'))
Add-Result 's6_unit' (Run-Script 's6_unit' (Join-Path $Repo 'Tools\ue\run_s6_unit_test.ps1') (Join-Path $OutDir 's6reg_s6_unit_console.log'))
Add-Result 's6_room' (Run-Script 's6_room' (Join-Path $Repo 'Tools\ue\run_s6_room_test.ps1') (Join-Path $OutDir 's6reg_s6_room_console.log'))

Write-Host '===== S6 REGRESSION SUMMARY ====='
$allOk = $true
foreach ($r in $results) {
    Write-Host ("{0} = {1}" -f $r.Name, $r.Ok)
    if (-not $r.Ok) { $allOk = $false }
}
Write-Host "OVERALL = $allOk"
if ($allOk) { exit 0 } else { exit 1 }
