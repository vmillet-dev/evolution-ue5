# Several suites of the interface at the same time, four games at once: one line of result each, exit 1 if one fails.
#   .\Tools\CaptureParallel.ps1 interface_hud,interface_tools,interface_find
#   .\Tools\CaptureParallel.ps1 "-Book","-Large -Book","interface_large -Culture en -Height 720"
# A run is the name of a script of checks (Tools\Scripts), or the options of CaptureUI.ps1. Measures of cost never go through here: alone on the machine.
param([Parameter(Mandatory)][string[]]$Runs, [int]$Lanes = 4)
$root = Split-Path -Parent $PSScriptRoot
$logs = Join-Path $root "Saved\UI\runs"
New-Item -ItemType Directory -Force $logs | Out-Null
$clock = [Diagnostics.Stopwatch]::StartNew()
$waiting = [Collections.Queue]::new()
$Runs | ForEach-Object { $_ -split ',' } | Where-Object { $_.Trim() } | ForEach-Object { $waiting.Enqueue($_.Trim()) }
$running = @(); $failed = 0; $n = 0
while ($waiting.Count -or $running.Count) {
    while ($waiting.Count -and $running.Count -lt $Lanes) {
        $run = $waiting.Dequeue(); $n++
        $options = if ($run.StartsWith("-")) { $run } else { "-Checks $run" }
        if ($options -notmatch '-Culture') { $options += " -Culture fr" }
        if ($options -notmatch '-Height') { $options += " -Height 1080" }
        $out = Join-Path $logs "$n.txt"
        $p = Start-Process powershell -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\CaptureUI.ps1`" $options" -WorkingDirectory $root -WindowStyle Hidden -RedirectStandardOutput $out -RedirectStandardError "$out.err" -PassThru
        $null = $p.Handle
        $running += [pscustomobject]@{ Name = $run; Process = $p; Out = $out }
    }
    Start-Sleep -Milliseconds 300
    foreach ($r in @($running | Where-Object { $_.Process.HasExited })) {
        $running = @($running | Where-Object { $_ -ne $r })
        if ($r.Process.ExitCode -eq 0) { "ok      $(Get-Content $r.Out -Tail 1)" }
        else { $failed++; "FAILED  $($r.Name): $((Get-Content "$($r.Out).err" -TotalCount 1))" }
    }
}
"$n runs, $failed failed, $([int]$clock.Elapsed.TotalSeconds) s"
exit $(if ($failed) { 1 } else { 0 })
