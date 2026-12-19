# Standalone captures, without clearing the player's screenshot directory.
param([ValidateSet("fr","en")] [string]$Culture="fr",
      [ValidateSet(720,1080,1440)] [int]$Height=1080,
      [switch]$Menu, [switch]$Large)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\EvoEnv.ps1"
$width = [int]($Height * 16 / 9)
$tag = "$Culture-$Height" + $(if ($Large) { "-large" })
$out = Join-Path $EvoRoot "Saved\UI\$tag"
New-Item -ItemType Directory -Force $out | Out-Null
$map = if ($Menu) { "L_MainMenu" } else { "L_Planet" }
$scriptFile = if ($Menu) { "menu.txt" } else { "ui.txt" }
$log = Join-Path $out "$map.log"
$scriptPath = Join-Path $PSScriptRoot "Scripts\$scriptFile"
$run = [guid]::NewGuid().ToString("N")
$scriptText = (Get-Content $scriptPath -Raw) -replace 'evo.Shot ', "evo.Shot ${run}_"
$scriptText | Set-Content "$out\$scriptFile" -Encoding ascii
$gameArgs = @("`"$EvoProject`"", "/Game/Maps/$map", "-game", "-RenderOffscreen", "-ForceRes",
    "-ResX=$width", "-ResY=$Height", "-culture=$Culture", "-unattended", "-NoSound", "-nosplash",
    "-abslog=`"$log`"", "-EvoScript=`"$out\$scriptFile`"")
if ($Large) { $gameArgs += "-EvoLargeText" }
$p = Start-Process -FilePath $EvoEditor -ArgumentList $gameArgs -WindowStyle Hidden -PassThru
if (-not $p.WaitForExit(110000)) { Stop-Process -Id $p.Id; throw "Timeout ($log)" }
if ($p.ExitCode -ne 0) { throw "Game exited with $($p.ExitCode) ($log)" }
foreach ($match in [regex]::Matches($scriptText, 'evo\.Shot (\w+)')) {
    $file = $match.Groups[1].Value
    $path = Join-Path $EvoRoot "Saved\Screenshots\WindowsEditor\Evolution\$file.png"
    $dest = Join-Path $out ($file.Substring($run.Length + 1) + '.png')
    Move-Item -LiteralPath $path -Destination $dest -Force
    Write-Output $dest
}
