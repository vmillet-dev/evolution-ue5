# Compiles the editor target (game + editor modules). The editor must be closed (or use Live Coding).
. "$PSScriptRoot\EvoEnv.ps1"
$log = Join-Path $EvoLogs "build.log"
& (Join-Path $EvoEngine "Engine\Build\BatchFiles\Build.bat") evolutionEditor Win64 Development "-Project=$EvoProject" -WaitMutex *> $log
$code = $LASTEXITCODE
Get-Content $log | Select-String -Pattern "error|Error:|warning C4|Result:|Total execution" | Select-Object -First 60 | ForEach-Object { $_.Line }
"EXIT=$code (full log: $log)"
exit $code
