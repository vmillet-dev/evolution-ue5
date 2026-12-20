# Launches the game (standalone, windowed). With -Script, runs a dev script (Tools/Scripts/*.txt)
# made of console commands and "wait <seconds>" lines; screenshots land in Saved/Screenshots/Evolution.
#   .\Tools\RunGame.ps1
#   .\Tools\RunGame.ps1 -Script Tools\Scripts\smoke.txt
#   .\Tools\RunGame.ps1 -Script Tools\Scripts\menu.txt -Map /Game/Maps/L_MainMenu
# -Offscreen: no window (the desktop stays free); -Tail: number of log lines shown.
param([string]$Script = "", [string]$Map = "/Game/Maps/L_Planet", [int]$Timeout = 900, [switch]$Offscreen, [int]$Tail = 80)
. "$PSScriptRoot\EvoEnv.ps1"
$log = Join-Path $EvoLogs "game.log"
$shots = Join-Path $EvoRoot "Saved\Screenshots\WindowsEditor\Evolution"
Remove-Item (Join-Path $shots "*.png") -ErrorAction SilentlyContinue
$gameArgs = @("`"$EvoProject`"", $Map, "-game", "-windowed", "-ResX=1600", "-ResY=900", "-log", "-NoSound", "-abslog=`"$log`"")
if ($Script) { $gameArgs += "-EvoScript=`"$((Resolve-Path $Script).Path)`"" }
if ($Offscreen) { $gameArgs += @("-RenderOffscreen", "-ForceRes", "-unattended", "-nosplash") }
$p = if ($Offscreen) { Start-Process -FilePath $EvoEditor -ArgumentList $gameArgs -WindowStyle Hidden -PassThru }
    else { Start-Process -FilePath $EvoEditor -ArgumentList $gameArgs -PassThru }
if (-not $Script) { "Started (pid $($p.Id))"; exit 0 }
if (-not $p.WaitForExit($Timeout * 1000)) { Stop-Process -Id $p.Id -Force; "TIMEOUT" }
Get-Content $log | Select-String -Pattern "LogEvolution|Error:|Ensure|Assertion|Fatal|Failed to compile" | Where-Object { $_.Line -notmatch "LogEOS|LogHttp|aqProf|Vtune|WinPix" } | Select-Object -Last $Tail | ForEach-Object { $_.Line }
Get-ChildItem $shots -ErrorAction SilentlyContinue | Select-Object Name, Length
