# Self-tests in parallel, without rendering: each lane is a process of its own that plays its scripts one after the other
# ("a+b": same lane, for scripts that write the same test slot). Prints the verdict lines of each script; exit 1 on a failure.
#   .\Tools\ChecksParallel.ps1 -Lanes "actions","fields","hands+gaits"
param([Parameter(Mandatory)][string[]]$Lanes, [int]$Together = 5, [int]$Timeout = 400)
. "$PSScriptRoot\EvoEnv.ps1"
$work = Join-Path $EvoLogs "checks"
New-Item -ItemType Directory -Force $work | Out-Null
$start = Get-Date
$waiting = [System.Collections.Queue]::new()
# Called from another shell, the lanes come as one text.
foreach ($lane in ($Lanes -split ",")) { $waiting.Enqueue([System.Collections.Queue]::new([string[]]$lane.Split("+"))) }
$running = @(); $failed = 0
function Start-Check($lane) {
	$name = $lane.Dequeue(); $log = Join-Path $work "$name.log"
	$script = (Resolve-Path (Join-Path $PSScriptRoot "Scripts\$name.txt")).Path
	$gameArgs = @("`"$EvoProject`"", "/Game/Maps/L_Planet", "-game", "-nullrhi", "-unattended", "-nosplash", "-NoSound", "-log", "-abslog=`"$log`"", "-EvoScript=`"$script`"")
	@{ name = $name; log = $log; lane = $lane; at = Get-Date; process = (Start-Process -FilePath $EvoEditor -ArgumentList $gameArgs -WindowStyle Hidden -PassThru) }
}
while ($waiting.Count -or $running.Count) {
	while ($running.Count -lt $Together -and $waiting.Count) { $running += Start-Check $waiting.Dequeue() }
	Start-Sleep -Milliseconds 300
	$left = @()
	foreach ($run in $running) {
		$seconds = [math]::Round(((Get-Date) - $run.at).TotalSeconds)
		$late = $seconds -gt $Timeout
		if (-not $run.process.HasExited -and -not $late) { $left += $run; continue }
		if ($late) { Stop-Process -Id $run.process.Id -Force -ErrorAction SilentlyContinue }
		$lines = @(Select-String -Path $run.log -Pattern "LogEvolution.*(PASSED|FAILED|MISMATCH)|Assertion failed|Fatal error|Ensure condition failed" | ForEach-Object { $_.Line -replace '^.*?LogEvolution: (Display: |Error: |Warning: )?', '' })
		$bad = @($lines | Where-Object { $_ -cmatch "FAILED|MISMATCH|Assertion|Fatal|Ensure" })
		if ($late -or $bad.Count -or -not $lines.Count) { ++$failed }
		"== {0}: {1} s, {2} verdicts, {3} failures{4}" -f $run.name, $seconds, $lines.Count, $bad.Count, $(if ($late) { " TIMEOUT" } else { "" })
		$(if ($bad.Count) { $bad | Select-Object -First 6 } else { $lines | Select-Object -Last 2 }) | ForEach-Object { "   " + $_.Substring(0, [math]::Min(190, $_.Length)) }
		if ($run.lane.Count) { $left += Start-Check $run.lane }
	}
	$running = $left
}
"ChecksParallel: {0} s, {1} scripts failed or without a verdict" -f [math]::Round(((Get-Date) - $start).TotalSeconds), $failed
if ($failed) { exit 1 }
