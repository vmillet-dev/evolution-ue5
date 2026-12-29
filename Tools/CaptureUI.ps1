# Standalone captures, without clearing the player's screenshot directory. Runs at the same time are independent (own log, own files).
#   .\Tools\CaptureUI.ps1 -Checks interface         # any script of Tools\Scripts made of evo.CheckUI / evo.Test* checks and captures
param([ValidateSet("fr","en")] [string]$Culture="fr",
      [ValidateSet(720,1080,1440)] [int]$Height=1080,
      [switch]$Menu, [switch]$Large, [switch]$Laboratory, [switch]$Book, [string]$Checks = "",
      [int]$Width = 0)   # another shape of screen than 16:9 (2560 x 1080, 1440 x 1080...)
$ErrorActionPreference = "Stop"
if ($Menu -and $Laboratory) { throw "Choose either -Menu or -Laboratory." }
. "$PSScriptRoot\EvoEnv.ps1"
$tag = "$Culture-$Height" + $(if ($Width) { "x$Width" }) + $(if ($Large) { "-large" })
if (-not $Width) { $Width = [int]($Height * 16 / 9) }
if ($Laboratory) { $tag += "-lab" }
if ($Book) { $tag += "-book" }
if ($Checks) { $tag += "-$Checks" }
$out = Join-Path $EvoRoot "Saved\UI\$tag"
New-Item -ItemType Directory -Force $out | Out-Null
$map = if ($Menu) { "L_MainMenu" } else { "L_Planet" }
$scriptFile = if ($Checks) { "$Checks.txt" } elseif ($Menu) { "menu.txt" } elseif ($Laboratory) { "laboratory.txt" } elseif ($Book) { "book.txt" } else { "ui.txt" }
$log = Join-Path $out "$map.log"
$scriptPath = Join-Path $PSScriptRoot "Scripts\$scriptFile"
$run = [guid]::NewGuid().ToString("N")
$scriptText = (Get-Content $scriptPath -Raw) -replace 'evo.Shot ', "evo.Shot ${run}_"
# Exercise save/restore in a separate test slot without replacing an existing save.
if ($Laboratory) { $scriptText = $scriptText.Replace("EvoLabTest", "EvoUITest_$run") }
$scriptText | Set-Content "$out\$scriptFile" -Encoding ascii
$gameArgs = @("`"$EvoProject`"", "/Game/Maps/$map", "-game", "-EvoTestUI", "-RenderOffscreen", "-ForceRes",
    "-ResX=$width", "-ResY=$Height", "-culture=$Culture", "-unattended", "-NoSound", "-nosplash",
    "-abslog=`"$log`"", "-EvoScript=`"$out\$scriptFile`"")
if ($Large) { $gameArgs += "-EvoLargeText" }
$p = Start-Process -FilePath $EvoEditor -ArgumentList $gameArgs -WindowStyle Hidden -PassThru
if (-not $p.WaitForExit(240000)) { Stop-Process -Id $p.Id; throw "Timeout ($log)" }
if ($p.ExitCode -ne 0) { throw "Game exited with $($p.ExitCode) ($log)" }
foreach ($match in [regex]::Matches($scriptText, 'evo\.Shot (\w+)')) {
    $file = $match.Groups[1].Value
    $path = Join-Path $EvoRoot "Saved\Screenshots\WindowsEditor\Evolution\$file.png"
    $dest = Join-Path $out ($file.Substring($run.Length + 1) + '.png')
    $png = [IO.File]::ReadAllBytes($path)
    $actualWidth = $png[18] * 256 + $png[19]
    $actualHeight = $png[22] * 256 + $png[23]
    if ($actualWidth -ne $width -or $actualHeight -ne $Height) { throw "Unexpected size for $file ($actualWidth x $actualHeight)" }
    Move-Item -LiteralPath $path -Destination $dest -Force
    Write-Output $dest
}

# An image can exist even if a command was missing or an interaction failed.
$report = Get-Content -LiteralPath $log -Raw
if ($report -match 'Failed to compile Material (\S+)') { throw "A material does not compile: $($Matches[1]) ($log)" }
$expected = [regex]::Matches($scriptText, '(?m)^evo\.(CheckUI|CheckMenu|CheckMoment|CheckPhoto|TestPlanets|TestPreview|TestOptions|TestLab|TestEdition|TestResearch|TestChronicle|TestLife|TestSetup|TestChallenge) (\w+)')
foreach ($check in $expected) {
    $label = $check.Value
    if ($report -notmatch ([regex]::Escape($label) + ': PASSED')) { throw "Missing check $label ($log)" }
}
$passed = [regex]::Matches($report, 'LogEvolution: Display: evo\.(CheckUI|CheckMenu|CheckMoment|CheckPhoto|TestPlanets|TestPreview|TestOptions|TestLab|TestEdition|TestResearch|TestChronicle|TestLife|TestSetup|TestChallenge) \w+: PASSED')
if ($passed.Count -ne $expected.Count -or $report -match 'LogEvolution: (Error|.*evo\.\w+ .*FAILED)|Ensure condition failed|Fatal error') {
    throw "UI checks failed ($log)"
}
if ($expected.Count) { Write-Output "$tag - $($passed.Count) checks passed" }
else { Write-Output "$tag - menu captured at ${width}x$Height" }
