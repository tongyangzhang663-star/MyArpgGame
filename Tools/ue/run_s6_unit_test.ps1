# S6 single-process headless test (-TrainS6Unit)
# Usage: powershell.exe -NoProfile -ExecutionPolicy Bypass -File 'Tools/ue/run_s6_unit_test.ps1' [-TimeoutSeconds 420] [-ExtraArgs '...']
param(
    [int]$TimeoutSeconds = 420,
    [string]$ExtraArgs = ''
)
$ErrorActionPreference = 'Stop'
$Repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$UE = 'F:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Proj = Join-Path $Repo 'train.uproject'
$Map = '/Game/Dev/L_CombatGym'
$OutDir = Join-Path $Repo 'Saved\Tools'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$Log = Join-Path $OutDir 's6_unit_test.log'
$Err = Join-Path $OutDir 's6_unit_test.err'
foreach ($f in @($Log, $Err)) { if (Test-Path $f) { Remove-Item -Force $f } }
$prof = Join-Path $Repo 'Saved\SaveGames\Profiles'
Get-ChildItem -Path $prof -Filter 'Test_S6*' -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName | ForEach-Object { Remove-Item -Force $_ -ErrorAction SilentlyContinue }

$CommonArgs = @(
    "`"$Proj`"",
    "`"$Map`"",
    '-game', '-nullrhi', '-unattended', '-nosplash', '-log', '-stdout', '-FullStdOutLogOutput',
    '-TrainAutoEnterPersonalWorld', '-ProfileId=Test_S6Unit', '-TrainS6Unit'
)
if ($ExtraArgs -ne '') { $CommonArgs += $ExtraArgs.Split(' ') }

$proc = Start-Process -FilePath $UE -ArgumentList $CommonArgs -RedirectStandardOutput $Log -RedirectStandardError $Err -PassThru -WindowStyle Hidden
$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 500
    if ($proc.HasExited) { break }
}
if (-not $proc.HasExited) {
    Write-Host 'S6 UNIT: timeout, killing process'
    try { $proc.Kill() } catch {}
}

$text = if (Test-Path $Log) { [string](Get-Content -Raw -ErrorAction SilentlyContinue $Log) } else { '' }
Write-Host '----- S6Unit markers -----'
([regex]::Matches($text, '\[S6Unit\][^\r\n]*') | ForEach-Object { $_.Value }) | Select-Object -Last 300 | ForEach-Object { Write-Host $_ }
$result = [regex]::Match($text, '\[S6Unit\] RESULT: (PASS|FAIL) \(pass=(\d+) fail=(\d+)\)')
$ok = ($result.Success -and $result.Groups[1].Value -eq 'PASS')

if ($ok) {
    Write-Host '===== S6 UNIT TEST: PASS ====='
    exit 0
} else {
    Write-Host '===== S6 UNIT TEST: FAIL ====='
    Write-Host "Log: $Log"
    exit 1
}
