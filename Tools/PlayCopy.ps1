# The game of a player in a folder apart (Saved\Player\<name>): former saves copied as planets at the first launch, moments kept by themselves and when the game closes.
# Nothing is switched off, unlike a script of RunGame.ps1; and nothing of Saved\SaveGames is written: its files are compared before and after (exit 1 if one moved).
#   .\Tools\PlayCopy.ps1 -Name first -Script Tools\Scripts\player_first.txt -Saves Saved\SaveGames\EvolutionSave.sav,Saved\SaveGames\EvolutionBefore.sav -Auto 15
#   .\Tools\PlayCopy.ps1 -Name first -Script Tools\Scripts\player_again.txt -Keep       # the same player comes back
# -Saves: copied into that folder first. -Keep: the folder as the last launch left it. -Auto: seconds between two automatic moments.
param([string]$Name = "player", [Parameter(Mandatory = $true)][string]$Script, [string[]]$Saves = @(), [switch]$Keep, [float]$Auto = 0, [string]$Map = "/Game/Maps/L_Planet", [int]$Timeout = 240)
. "$PSScriptRoot\EvoEnv.ps1"
if ($Name -notmatch '^[A-Za-z0-9_-]+$') { throw "A plain name: $Name" }
$file = (Resolve-Path $Script -ErrorAction Stop).Path
$real = Join-Path $EvoRoot "Saved\SaveGames"
$own = Join-Path $EvoRoot "Saved\Player\$Name"
function Get-Prints([string]$Folder) { Get-ChildItem $Folder -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.FullName -notmatch 'EvoScript' } | ForEach-Object { (Get-FileHash $_.FullName).Hash + "  " + $_.FullName.Substring($Folder.Length) } }
$before = Get-Prints $real
if (-not $Keep -and (Test-Path $own)) { Remove-Item $own -Recurse -Force }
$slots = Join-Path $own "Saved\SaveGames"
New-Item -ItemType Directory -Force $slots | Out-Null
foreach ($one in ($Saves | ForEach-Object { $_ -split "," })) { Copy-Item $one $slots -Force -ErrorAction Stop }
$copies = Get-ChildItem $slots -Filter *.sav | ForEach-Object { (Get-FileHash $_.FullName).Hash + "  " + $_.Name }
$log = Join-Path $EvoLogs "player_$Name.log"
$arguments = @("`"$EvoProject`"", $Map, "-game", "-windowed", "-ResX=1600", "-ResY=900", "-log", "-NoSound", "-RenderOffscreen", "-ForceRes", "-unattended", "-nosplash", "-abslog=`"$log`"",
    "-UserDir=`"$($own.Replace('\', '/'))/`"", "-EvoPlay=`"$file`"")
if ($Auto -gt 0) { $arguments += "-ini:Game:[/Script/evolution.EvoProjectSettings]:AutoSaveInterval=$($Auto.ToString([Globalization.CultureInfo]::InvariantCulture))" }
$p = Start-Process -FilePath $EvoEditor -ArgumentList $arguments -WindowStyle Hidden -PassThru
if (-not $p.WaitForExit($Timeout * 1000)) { Stop-Process -Id $p.Id -Force; "TIMEOUT" }
Get-Content $log -Encoding UTF8 | Select-String -Pattern "LogEvolution|Error:|Ensure|Assertion|Fatal" | Where-Object { $_.Line -notmatch "LogEOS|LogHttp|LogAutomationTest" } | ForEach-Object { $_.Line -replace '^.*LogEvolution: (Display: |Warning: )?', '' }
$moved = @(Compare-Object @($before) @(Get-Prints $real))
$touched = @(Compare-Object @($copies) @(Get-ChildItem $slots -Filter *.sav | ForEach-Object { (Get-FileHash $_.FullName).Hash + "  " + $_.Name }))
"Saves of the player: " + $(if ($moved.Count) { "CHANGED"; $moved | Out-String } else { "$(@($before).Count) files, none touched" })
"Copies given to the game: " + $(if ($touched.Count) { "CHANGED"; $touched | Out-String } else { "$(@($copies).Count) files, none touched" })
if ($moved.Count -or $touched.Count) { exit 1 }
