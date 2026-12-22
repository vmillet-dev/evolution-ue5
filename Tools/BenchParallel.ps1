# Witness benches in parallel: the runs of bench_witness.txt (same seeds, every one replayed), split between processes without
# rendering, then gathered in Saved\Witness\<Name>\bench_witness for Tools\CompareBench.ps1. About a third of the time of
# Witness.ps1; the costs per step it writes are not comparable (the processes share the machine): use evo.StepCost alone.
#   .\Tools\BenchParallel.ps1 -Name essai -Reference Tools\Fixtures\Witness\7E2
param([Parameter(Mandatory)][string]$Name, [string]$Reference = "", [int]$Timeout = 600)
. "$PSScriptRoot\EvoEnv.ps1"
$bench = Join-Path $EvoRoot "Saved\Bench"
$out = Join-Path $EvoRoot "Saved\Witness\$Name\bench_witness"
$work = Join-Path $EvoLogs "parallel"
New-Item -ItemType Directory -Force $out, $work | Out-Null
Get-ChildItem $out -Filter "bench_*.csv" | Remove-Item
# Seeds of the bench: start + 7919 x index. The number of seeds differs from one part to the next, so do the file names.
$second = 1000 + 5 * 7919; $third = 1000 + 7 * 7919
$parts = @(
	@{ config = "s10_m10_p0"; args = "10 10 0 1" }, @{ config = "s10_m12_p3"; args = "10 12 3 1" },
	@{ config = "s10_m30_p5"; args = "5 30 5 1" }, @{ config = "s10_m30_p5"; args = "2 30 5 1 $second" }, @{ config = "s10_m30_p5"; args = "3 30 5 1 $third" })
$start = Get-Date
$runs = for ($i = 0; $i -lt $parts.Count; ++$i) {
	$script = Join-Path $work "part$i.txt"; $log = Join-Path $work "part$i.log"
	"wait 3", "evo.Bench $($parts[$i].args)", "wait 1", "evo.Quit" | Out-File $script -Encoding ascii
	$gameArgs = @("`"$EvoProject`"", "/Game/Maps/L_Planet", "-game", "-nullrhi", "-unattended", "-nosplash", "-NoSound", "-log", "-abslog=`"$log`"", "-EvoScript=`"$script`"")
	@{ part = $parts[$i]; log = $log; process = (Start-Process -FilePath $EvoEditor -ArgumentList $gameArgs -WindowStyle Hidden -PassThru) }
}
$failed = 0
foreach ($run in $runs) {
	$left = [math]::Max(1, $Timeout - ((Get-Date) - $start).TotalSeconds)
	if (-not $run.process.WaitForExit([int]($left * 1000))) { Stop-Process -Id $run.process.Id -Force; "TIMEOUT $($run.part.args)"; ++$failed; continue }
	$bad = @(Select-String -Path $run.log -Pattern "LogEvolution.*FAILED|Assertion failed|Fatal error|Ensure condition failed|MISMATCH")
	if ($bad.Count) { ++$failed; $bad | Select-Object -First 3 | ForEach-Object { $_.Line } }
	$written = Select-String -Path $run.log -Pattern "(bench_\d{8}-\d{6}_s\d+_m\d+_p\d+\.csv)" | Select-Object -Last 1
	if (-not $written) { "NO BENCH in $($run.log)"; ++$failed; continue }
	$rows = Get-Content (Join-Path $bench $written.Matches.Groups[1].Value)
	$file = Join-Path $out "bench_$($run.part.config).csv"
	if (Test-Path $file) { $rows = $rows | Select-Object -Skip 1 }
	$rows | Out-File $file -Append -Encoding utf8
}
"BenchParallel: {0} s, {1} failures, {2}" -f [math]::Round(((Get-Date) - $start).TotalSeconds), $failed, $out
if ($failed) { exit 1 }
if ($Reference) { & (Join-Path $PSScriptRoot "CompareBench.ps1") $Reference $Name; exit $LASTEXITCODE }
