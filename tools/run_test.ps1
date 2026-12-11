# Runs Artematica.exe from game\ on a hidden desktop of its own (tools/deskrun.c): nothing appears on the user's
# screen, the real mouse and keyboard are untouched, the game is silent unless -Sound.
# Our ddraw.dll saves the frames it shows to game\shots every -ShotsEvery seconds (TOTO_SHOTS); the log is
# game\ddraw_log.txt, printed at the end.
# Usage: pwsh -File tools/run_test.ps1 [-Seconds 30] [-ShotsEvery 2] [-LogLevel 2]
#        [-Keys "8:Esc 12:Right+2000"] (TOTO_TEST_KEYS: seconds:DirectInput key names, ~ joins keys, +ms holds)
#        [-Clicks "10:320,240 14:500,300"] (TOTO_TEST_CLICKS: seconds:x,y of the game's 640x480 screen)
#        [-Ini "display.filter=smooth"] [-WinShots 5] [-Game dist\TotoSapore] [-Sound]
#        [-Actions "20:syskey * 13"] (DESKRUN_ACTIONS: messages posted to the window, see tools/deskrun.c)
param([int]$Seconds = 30, [int]$ShotsEvery = 2, [int]$LogLevel = 2, [string]$Ini = "", [int]$WinShots = 0,
      [string]$Keys = "", [string]$Clicks = "", [string]$Actions = "", [switch]$Sound, [string]$Game = "game")

$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $root $Game
$deskrun = Join-Path $root "wrapper\build\tools\Release\deskrun.exe"
$out = Join-Path $root "scratch\test"
New-Item -ItemType Directory -Force $out | Out-Null
if (Get-Process Artematica -ErrorAction SilentlyContinue) { Write-Error "Artematica.exe is already running"; exit 1 }

Remove-Item (Join-Path $dir "shots\*") -ErrorAction SilentlyContinue
$env:TOTO_LOG_LEVEL = $LogLevel
$env:TOTO_SHOTS = $ShotsEvery
$env:TOTO_TEST_INPUT = "1"
$env:TOTO_MUTE = if ($Sound) { "0" } else { "1" }
$env:TOTO_TEST_KEYS = $Keys
$env:TOTO_TEST_CLICKS = $Clicks
$env:DESKRUN_ACTIONS = $Actions

$iniPath = Join-Path $dir "TotoSaporeRevived.ini"
$iniBackup = Get-Content $iniPath -Raw
# the game on the hidden desktop must never hold the user's cursor (ClipCursor is session-wide)
$Ini = "mouse.capture=0;$Ini"
foreach ($set in ($Ini -split ';' | Where-Object { $_ })) {
    # "section.key=value"
    $sk, $value = $set -split '=', 2
    $section, $key = $sk -split '\.', 2
    $in = $false; $done = $false
    $lines = foreach ($l in (Get-Content $iniPath)) {
        if ($l -match '^\[(.+)\]') { $in = $matches[1] -eq $section }
        if ($in -and -not $done -and $l -match "^$key=") { "$key=$value"; $done = $true } else { $l }
    }
    Set-Content $iniPath $lines
}

Remove-Item (Join-Path $out "win_*.bmp") -ErrorAction SilentlyContinue
& $deskrun $Seconds $WinShots $out (Join-Path $dir "Artematica.exe")
"exit code $LASTEXITCODE"
Set-Content $iniPath $iniBackup -NoNewline
"--- ddraw_log.txt"
Get-Content (Join-Path $dir "ddraw_log.txt") -Tail 120
"--- shots"
Get-ChildItem (Join-Path $dir "shots") -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Name
