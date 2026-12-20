# Full translation pass: gather the texts, fill the French PO from the JSON dictionaries, then compile (and re-export) it.
# Prints the sentences still missing: add them to Tools/Localization/translations_fr_phase6.json and run it again.
. "$PSScriptRoot\EvoEnv.ps1"
& "$PSScriptRoot\Localize.ps1" | Out-Null
$json = Get-ChildItem "$PSScriptRoot\Localization\translations_fr_*.json" | Sort-Object Name | ForEach-Object { $_.FullName }
$report = node "$PSScriptRoot\Localization\apply_po.js" "$EvoRoot\Content\Localization\Game\fr\Game.po" @json
$report
& "$PSScriptRoot\Localize.ps1" | Select-Object -Last 1
