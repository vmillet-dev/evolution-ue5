# Generates the project assets (meshes, icons, materials, data, widgets, blueprints, maps).
# Existing assets are kept unless -Force is given. Examples:
#   .\Tools\BuildContent.ps1
#   .\Tools\BuildContent.ps1 "-Force -Only=Materials,Widgets"
#   .\Tools\BuildContent.ps1 "-Inspect"
param([string]$Extra = "")
. "$PSScriptRoot\EvoEnv.ps1"
$log = Join-Path $EvoLogs "content.log"
$cmdArgs = @($EvoProject, "-run=EvoBuildContent", "-unattended", "-nopause", "-nosplash", "-NoSound", "-stdout", "-FullStdOutLogOutput")
if ($Extra) { $cmdArgs += $Extra.Split(" ", [System.StringSplitOptions]::RemoveEmptyEntries) }
& $EvoEditorCmd @cmdArgs *> $log
$code = $LASTEXITCODE
Get-Content $log | Select-String -Pattern "LogEvoBuilder|Error|Ensure|Assertion|Fatal" | Where-Object { $_.Line -notmatch "LogEOS|LogHttp|DerivedDataCache" } | Select-Object -Last 120 | ForEach-Object { $_.Line }
"EXIT=$code (full log: $log)"
exit $code
