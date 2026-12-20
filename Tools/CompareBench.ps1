# Compares the benches of two witnesses seed by seed: every biological column and the checksum must be equal; the costs
# (step_ms, step_ms_max) are only reported. Each argument is an archive of Witness.ps1 or a folder of bench CSV files
# (the committed reference: Tools\Fixtures\Witness\7A). Exit code 1 on any difference.
#   .\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7A 7A-apres
param([Parameter(Mandatory)][string]$Reference, [Parameter(Mandatory)][string]$Candidate)
. "$PSScriptRoot\EvoEnv.ps1"
$costs = @("step_ms", "step_ms_max")
function Get-BenchFolder([string]$Path) {
	foreach ($try in @((Join-Path $EvoRoot "Saved\Witness\$Path\bench_witness"), (Join-Path $EvoRoot $Path), $Path)) { if (Test-Path $try) { return $try } }
	throw "No bench folder: $Path"
}
# Benches are paired by configuration (bench_<date>_s10_m30_p5.csv), never by date.
function Read-Benches([string]$Folder) {
	$all = @{}
	foreach ($file in (Get-ChildItem $Folder -Filter "bench_*.csv" | Sort-Object Name)) { $all[($file.BaseName -replace "^bench_(\d{8}-\d{6}_)?", "")] = Import-Csv $file.FullName }
	return $all
}
$a = Read-Benches (Get-BenchFolder $Reference)
$b = Read-Benches (Get-BenchFolder $Candidate)
$different = 0; $same = 0
if ($a.Count -eq 0) { "No reference bench"; exit 1 }
foreach ($key in ($a.Keys | Sort-Object)) {
	if (-not $b.ContainsKey($key)) { "MISSING $key in the candidate"; ++$different; continue }
	$replays = 0
	foreach ($row in $a[$key]) {
		$other = $b[$key] | Where-Object { $_.seed -eq $row.seed }
		if (-not $other) { "MISSING $key seed $($row.seed)"; ++$different; continue }
		$columns = @($row.PSObject.Properties.Name | Where-Object { $costs -notcontains $_ -and $_ -ne "deterministic" })
		$diff = @($columns | Where-Object { $row.$_ -ne $other.$_ })
		if ($diff.Count) { ++$different; "DIFFERENT $key seed $($row.seed): " + (($diff | Select-Object -First 8 | ForEach-Object { "$_ $($row.$_) -> $($other.$_)" }) -join ", ") } else { ++$same }
		if ($other.deterministic -eq "1") { ++$replays }
	}
	$mean = { param($rows) [math]::Round((($rows | ForEach-Object { [double]::Parse($_.step_ms, [cultureinfo]::InvariantCulture) } | Measure-Object -Average).Average), 4) }
	"{0}: {1} seeds, {2} replays identical, step {3} -> {4} ms" -f $key, $a[$key].Count, $replays, (& $mean $a[$key]), (& $mean $b[$key])
}
"CompareBench: {0} ({1} seeds identical, {2} different)" -f $(if ($different) { "FAILED" } else { "PASSED" }), $same, $different
exit [int]($different -gt 0)
