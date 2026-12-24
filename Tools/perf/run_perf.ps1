# Runs one unattended attempt per level with the engine's CSV profiler on, then prints a summary.
# Usage: pwsh Tools\perf\run_perf.ps1 [-Levels downtown,motorway,seaside] [-Tag name] [-Extra '-TotalledFrameBudgetMs=7.9']
# -Extra passes more switches to the game. A frame budget of 13.5 / 1.7 = 7.9 ms rehearses a processor 1.7 times slower.
# Close the game first: an unattended run never saves scores, but it does need the GPU to itself.
param(
    [string[]]$Levels = @('downtown', 'motorway', 'seaside'),
    [string]$Tag = 'perf',
    [int]$Seconds = 48,
    [string[]]$Extra = @()
)
$proj = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$uproject = (Join-Path $proj 'Totalled.uproject') -replace '\\', '/'
$csvDir = Join-Path $proj 'Saved\Profiling\CSV'
$outDir = Join-Path $proj "Saved\Profiling\$Tag"
New-Item -ItemType Directory -Force $outDir | Out-Null
$shots = Join-Path $env:TEMP "totalled_perf_shots"
New-Item -ItemType Directory -Force $shots | Out-Null
$files = @()
foreach ($lvl in $Levels) {
    $before = @(Get-ChildItem $csvDir -Filter *.csv -ErrorAction SilentlyContinue | ForEach-Object FullName)
    $a = @("`"$uproject`"", '-game', '-windowed', '-ResX=1920', '-ResY=1080', '-nosplash', '-nosound', '-RenderOffScreen',
        "-TotalledLevel=$lvl", '-TotalledAuto', '-TotalledAutoLane=test_line', '-ExecCmds="csvprofile start"',
        "-TotalledShots=$($shots -replace '\\','/')", "-TotalledShotEvery=$Seconds", '-TotalledShotCount=1') + $Extra
    $g = Start-Process -FilePath 'C:\Program Files\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -ArgumentList $a -PassThru
    if (-not $g.WaitForExit(300000)) { "TIMEOUT $lvl"; $g.Kill() }
    $new = @(Get-ChildItem $csvDir -Filter *.csv | Where-Object { $before -notcontains $_.FullName })
    $line = (Select-String -Path (Join-Path $proj 'Saved\Logs\Totalled.log') -Pattern 'AutoShots done').Line
    "== $lvl exit=$($g.ExitCode) $line"
    if ($new.Count -gt 0) {
        $dst = Join-Path $outDir "$lvl.csv"
        Move-Item $new[0].FullName $dst -Force
        $files += $dst
    }
}
if ($files.Count -gt 0) { python (Join-Path $PSScriptRoot 'analyse_csv.py') @files }
exit 0
