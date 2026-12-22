# Packages TOTALLED as a standalone Windows game and zips it as "Totalled V<n>.zip" in the Releases folder.
#
#   pwsh Tools\release\make_release.ps1 -Version 2
#
# The zip holds one folder, "Totalled V<n>", with Totalled.exe, the game's files and a read-me. Nothing from the
# Saved folder goes in: scores, settings and replays stay on the machine that made them.
param(
	[Parameter(Mandatory = $true)][int]$Version,
	[string]$Config = "Shipping",
	[string]$Engine = "C:\Program Files\UE_5.8"
)
$ErrorActionPreference = "Stop"

$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$Name = "Totalled V$Version"
$Out = Join-Path $Root "Releases"
$Build = Join-Path $Out "_build"
$Zip = Join-Path $Out "$Name.zip"
$Folder = Join-Path $Build $Name

if (Test-Path $Zip) { throw "$Zip already exists. Use the next release number, or delete it first." }
New-Item -ItemType Directory -Force $Out | Out-Null
if (Test-Path $Build) { Remove-Item -Recurse -Force $Build }

$Uat = Join-Path $Engine "Engine\Build\BatchFiles\RunUAT.bat"
& $Uat BuildCookRun "-project=$Root\Totalled.uproject" -noP4 -platform=Win64 "-clientconfig=$Config" `
	-build -cook -stage -pak -iostore -prereqs -nodebuginfo -nocompileeditor `
	-archive "-archivedirectory=$Build" -unattended -utf8output
if ($LASTEXITCODE -ne 0) { throw "Packaging failed (exit $LASTEXITCODE)." }

$Staged = Join-Path $Build "Windows"
if (-not (Test-Path (Join-Path $Staged "Totalled.exe"))) { throw "No Totalled.exe in $Staged." }
Rename-Item $Staged $Name

# Loose files the game reads by path must have made it across: a level, a model and the display font.
foreach ($Need in "Totalled\Content\TotalledData\Levels\downtown.json", "Totalled\Content\TotalledData\Voxels", "Totalled\Content\TotalledData\Fonts\Display.ttf") {
	if (-not (Test-Path (Join-Path $Folder $Need))) { throw "Missing from the package: $Need" }
}

(Get-Content (Join-Path $PSScriptRoot "README.txt") -Raw).Replace("{VERSION}", "$Version") |
	Set-Content (Join-Path $Folder "READ ME FIRST.txt") -Encoding utf8

Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($Folder, $Zip, [System.IO.Compression.CompressionLevel]::Optimal, $true)

$Size = [Math]::Round((Get-Item $Zip).Length / 1MB)
$Unpacked = [Math]::Round(((Get-ChildItem $Folder -Recurse -File | Measure-Object Length -Sum).Sum) / 1MB)
"Made $Zip ($Size MB, $Unpacked MB unpacked). The unpacked copy is in $Folder."
