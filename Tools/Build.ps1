# Compiles the editor target (game + editor modules). The editor must be closed (or use Live Coding).
# -IgnoreLiveCoding: build anyway while an editor with Live Coding runs ANOTHER copy of the project
# (UBT refuses because both use the same engine executable); never use it with this project's editor open.
# -Strict: the editor target, then the game, each file on its own (no unity file, no precompiled header). Finds a missing #include and
# what only links by luck. Takes about ten minutes, and the next ordinary build compiles everything again.
param([switch]$IgnoreLiveCoding, [switch]$Strict)
. "$PSScriptRoot\EvoEnv.ps1"
$extra = @()
if ($IgnoreLiveCoding) { $extra += "-NoHotReloadFromIDE" }
if ($Strict) { $extra += "-DisableUnity", "-NoPCH", "-NoSharedPCH" }
$targets = if ($Strict) { "evolutionEditor", "evolution" } else { "evolutionEditor" }
foreach ($target in $targets) {
	$log = Join-Path $EvoLogs $(if ($target -eq "evolution") { "build_game.log" } else { "build.log" })
	& (Join-Path $EvoEngine "Engine\Build\BatchFiles\Build.bat") $target Win64 Development "-Project=$EvoProject" -WaitMutex @extra *> $log
	$code = $LASTEXITCODE
	Get-Content $log | Select-String -Pattern "error|Error:|warning C4|Result:|Total execution" | Select-Object -First 60 | ForEach-Object { $_.Line }
	"EXIT=$code (full log: $log)"
	if ($code) { exit $code }
}
