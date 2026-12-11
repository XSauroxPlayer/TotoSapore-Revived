# Builds the playable release: the game files from the original CD plus our ddraw.dll, settings and readme.
# Usage: pwsh -File tools/make_dist.ps1 [-Disc "path\to\disc folder, .iso or .zip holding it"]
# Writes dist\TotoSapore\ and dist\TotoSapore-Revived.zip.
# Needs Python 3, 7-Zip and Visual Studio 2022 (C++).
param([string]$Disc = "")
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root "dist"
$game = Join-Path $dist "TotoSapore"
$zip = Join-Path $dist "TotoSapore-Revived.zip"
$sevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
if (-not (Test-Path $sevenZip)) { throw "7-Zip not found: $sevenZip" }

& (Join-Path $root "build.bat")
if ($LASTEXITCODE) { throw "build failed" }

Remove-Item $dist -Recurse -Force -ErrorAction SilentlyContinue
$discArgs = @()
if ($Disc) { $discArgs += "--disc", $Disc }
python (Join-Path $root "tools\build.py") @discArgs --out $game
if ($LASTEXITCODE) { throw "tools\build.py failed" }
Copy-Item (Join-Path $root "docs\README-Revived.txt") $game

# everything the game needs must be there
foreach ($f in "Artematica.exe", "Artematica.dat", "ddraw.dll", "TotoSaporeRevived.ini", "README-Revived.txt") {
    if (-not (Test-Path (Join-Path $game $f))) { throw "missing in the release: $f" }
}

& $sevenZip a -tzip -mx=7 $zip $game | Out-Null
if ($LASTEXITCODE) { throw "zip failed" }
Write-Output "$zip ($([math]::Round((Get-Item $zip).Length / 1MB)) MB)"
