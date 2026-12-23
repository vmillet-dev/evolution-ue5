# Trial of the trees of the 3D overhaul (Docs/Art/UNIVERS.md) in one go: compiles, makes the models of the trial, measures, takes the pictures.
# Close this project's editor first, and leave the machine alone meanwhile. Results in Saved\FoliageTrial: results.csv and one picture per view and flora.
# The game itself does not change; to look around in the trial while playing: evo.FloraSet Leafy | Painted | Nanite | Current in the console.
#   .\Tools\FoliageTrial.ps1
#   .\Tools\FoliageTrial.ps1 -SkipBuild    # already compiled
#   .\Tools\FoliageTrial.ps1 -Remake       # makes the models and flora sets again (after a change of the generator or of DA_FoliageRecipes)
#   .\Tools\FoliageTrial.ps1 -ReadOnly     # only the table of the last measures
param([switch]$SkipBuild, [switch]$Remake, [switch]$ReadOnly)
. "$PSScriptRoot\EvoEnv.ps1"
$out = Join-Path $EvoRoot "Saved\FoliageTrial"
$log = Join-Path $out "measures.log"
New-Item -ItemType Directory -Force $out | Out-Null

if (-not $ReadOnly) {
	if (-not $SkipBuild) {
		& (Join-Path $PSScriptRoot "Build.ps1")
		if ($LASTEXITCODE) { "The project does not compile: nothing was measured."; exit 1 }
	}
	$steps = if ($Remake) { "-Force -Only=Foliage" } else { "-Only=Foliage" }
	& (Join-Path $PSScriptRoot "BuildContent.ps1") $steps
	if ($LASTEXITCODE) { "The models of the trial were not made: nothing was measured."; exit 1 }

	& (Join-Path $PSScriptRoot "RunGame.ps1") -Offscreen -Script (Join-Path $PSScriptRoot "Scripts\foliage_trial.txt") | Out-Null
	Copy-Item (Join-Path $EvoLogs "game.log") $log -Force
	& (Join-Path $PSScriptRoot "RunGame.ps1") -Offscreen -Script (Join-Path $PSScriptRoot "Scripts\foliage_views.txt") | Out-Null
	Copy-Item (Join-Path $EvoLogs "game.log") (Join-Path $out "pictures.log") -Force
	Get-ChildItem (Join-Path $EvoRoot "Saved\Screenshots\WindowsEditor\Evolution") -Filter "foliage_*.png" -ErrorAction SilentlyContinue | Copy-Item -Destination $out -Force
}

# The measures come in the order of the script: a flora, then its three views.
$views = @{ "2.2" = "orbit"; "0.6" = "mid"; "0.06" = "ground" }
$flora = ""; $view = ""; $seen = @{}; $rows = @(); $row = $null
foreach ($line in Get-Content $log) {
	if ($line -match 'evo\.FloraSet (\w+): /Game') { $flora = $Matches[1] }
	elseif ($line -match 'Script> evo\.Camera ([\d.]+)') { $view = $views[$Matches[1]] }
	elseif ($line -match 'evo\.FrameCost: \d+ frames over') { $row = [ordered]@{ Flora = $flora; View = $view } }
	elseif ($row -and $line -match 'frame ([\d.]+) ms mean \((\d+) fps\), p95 ([\d.]+)') { $row.Frame = [double]$Matches[1]; $row.Fps = [int]$Matches[2]; $row.FrameP95 = [double]$Matches[3] }
	elseif ($row -and $line -match 'game thread ([\d.]+) ms p50.*render thread ([\d.]+) p50.*GPU ([\d.]+) p50, ([\d.]+) p95') {
		$row.Game = [double]$Matches[1]; $row.Render = [double]$Matches[2]; $row.Gpu = [double]$Matches[3]; $row.GpuP95 = [double]$Matches[4]
		# The flora of the game is measured twice, first and last.
		$key = "$flora $view"; $seen[$key] = 1 + $seen[$key]
		if ($seen[$key] -gt 1) { $row.Flora = "$flora (again)" }
		$rows += [pscustomobject]$row; $row = $null
	}
}
if (-not $rows.Count) { "No measure in $log"; exit 1 }
$rows | Export-Csv (Join-Path $out "results.csv") -NoTypeInformation -Encoding utf8
$invariant = [Globalization.CultureInfo]::InvariantCulture
$rows | Group-Object Flora | ForEach-Object {
	$line = [ordered]@{ Flora = $_.Name }
	foreach ($v in "orbit", "mid", "ground") {
		$m = $_.Group | Where-Object View -eq $v | Select-Object -First 1
		$line["$v (frame / GPU)"] = if ($m) { [string]::Format($invariant, "{0:0.00} / {1:0.00} ms", $m.Frame, $m.Gpu) } else { "-" }
	}
	[pscustomobject]$line
} | Format-Table -AutoSize | Out-String -Width 160
"Goal: 6.94 ms a frame (144 fps) with 2 000 animals. Details and pictures: $out"
$pictures = @(Get-ChildItem $out -Filter "foliage_*.png").Count
if ($pictures -ne 20) { "Only $pictures pictures out of 20 (see pictures.log)" }
$bad = @(Select-String -Path $log -Pattern "LogEvolution: Error|Failed to compile|Ensure condition failed|Fatal error|TIMEOUT")
if ($bad.Count) { "Errors in the log:"; $bad | Select-Object -First 5 | ForEach-Object { $_.Line }; exit 1 }
