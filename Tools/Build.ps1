# Compiles the editor target (game + editor modules). The editor must be closed (or use Live Coding).
# -IgnoreLiveCoding: build anyway while an editor with Live Coding runs ANOTHER copy of the project
# (UBT refuses because both use the same engine executable); never use it with this project's editor open.
param([switch]$IgnoreLiveCoding)
. "$PSScriptRoot\EvoEnv.ps1"
$log = Join-Path $EvoLogs "build.log"
$extra = @()
if ($IgnoreLiveCoding) { $extra += "-NoHotReloadFromIDE" }
& (Join-Path $EvoEngine "Engine\Build\BatchFiles\Build.bat") evolutionEditor Win64 Development "-Project=$EvoProject" -WaitMutex @extra *> $log
$code = $LASTEXITCODE
Get-Content $log | Select-String -Pattern "error|Error:|warning C4|Result:|Total execution" | Select-Object -First 60 | ForEach-Object { $_.Line }
"EXIT=$code (full log: $log)"
exit $code
