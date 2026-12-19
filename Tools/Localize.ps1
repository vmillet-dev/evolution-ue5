# Gathers the localisable texts, imports Content/Localization/Game/fr/Game.po and compiles the .locres files.
. "$PSScriptRoot\EvoEnv.ps1"
$log = Join-Path $EvoLogs "localize.log"
& $EvoEditorCmd $EvoProject "-run=GatherText" "-config=Config/Localization/Game.ini" "-unattended" "-nopause" "-nosplash" "-stdout" *> $log
$code = $LASTEXITCODE
Get-Content $log | Select-String -Pattern "Error|Warning: .*Loc|Success|Failed" | Select-Object -Last 40 | ForEach-Object { $_.Line }
"EXIT=$code (full log: $log)"
exit $code
