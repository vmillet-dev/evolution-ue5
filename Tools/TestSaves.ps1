# Save compatibility test: copies the fixture saves of older versions (Tools/Fixtures/Saves) into
# Saved/SaveGames, then runs Tools/Scripts/saves.txt, which loads them and logs the lineage records.
#   .\Tools\TestSaves.ps1
. "$PSScriptRoot\EvoEnv.ps1"
$saves = Join-Path $EvoRoot "Saved\SaveGames"
New-Item -ItemType Directory -Force $saves | Out-Null
Copy-Item (Join-Path $PSScriptRoot "Fixtures\Saves\*.sav") $saves -Force
& (Join-Path $PSScriptRoot "RunGame.ps1") -Script (Join-Path $PSScriptRoot "Scripts\saves.txt") | Out-Null
Get-Content (Join-Path $EvoLogs "game.log") | Select-String -Pattern "LogEvolution: (Display: )?(Script>|Lineage|  |Individuals|evo\.|Simulation restored|Save |t=)|Error:|Ensure|Fatal" | Where-Object { $_.Line -notmatch "LogAutomationTest" } | ForEach-Object { $_.Line -replace '^.*LogEvolution: (Display: )?', '' }
