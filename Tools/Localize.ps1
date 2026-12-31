# Presses four buttons of Tools > Localization Dashboard one after the other: Gather Text, Import Text, Compile Text, Export Text. Then says what is left to translate.
# The settings are those of the dashboard (Config/Localization/Game_*.ini, which it writes again at each click): change its target, never these files.
# Import gives the dashboard what the .po files say. A correction typed there and not exported would be lost: the command stops first, and shows it.
# Exit code: 0 everything is translated, 1 some texts are not, 2 stopped or failed.
. "$PSScriptRoot\EvoEnv.ps1"
$steps = "Gather", "Import", "Compile", "Export"
$settings = Join-Path $EvoRoot "Config\Localization"
$texts = Join-Path $EvoRoot "Content\Localization\Game"
$log = Join-Path $EvoLogs "localize.log"
$shown = 40

# The values given to a setting in the file of a step.
function Get-Setting([string]$Step, [string]$Name) {
	Get-Content (Join-Path $settings "Game_$Step.ini") | Where-Object { $_.StartsWith("$Name=") } | ForEach-Object { $_.Substring($Name.Length + 1) }
}

# The text a .po writes between quotes, sometimes over several lines.
function Read-Quoted([string]$Lines) {
	$text = $Lines.Trim()
	$text = $text.Substring(1, $text.Length - 2)
	if ($text.Contains('"')) { $text = [regex]::Replace($text, '((?:[^"\\]|\\.)*)"\s*"', '$1') }
	if (-not $text.Contains("\")) { return $text }
	[regex]::Replace($text, '\\(.)', { param($m) switch -CaseSensitive ($m.Groups[1].Value) { "n" { "`n" } "r" { "`r" } "t" { "`t" } default { $_ } } })
}

# Every text of a .po by its key ("Namespace,Name"): its English and its translation, empty when there is none.
function Read-Po([string]$Path) {
	$quoted = '((?:\s*"(?:[^"\\]|\\.)*")+)'
	$out = New-Object "System.Collections.Generic.Dictionary[string,object]"
	foreach ($m in [regex]::Matches([IO.File]::ReadAllText($Path), "msgctxt$quoted\s*msgid$quoted\s*msgstr$quoted")) {
		$out[(Read-Quoted $m.Groups[1].Value)] = @{ English = Read-Quoted $m.Groups[2].Value; Text = Read-Quoted $m.Groups[3].Value }
	}
	$out
}

# Every translation the dashboard holds, by the same key.
function Read-Archive([string]$Path) {
	$out = New-Object "System.Collections.Generic.Dictionary[string,string]"
	$left = New-Object System.Collections.Stack
	$left.Push(@("", ([IO.File]::ReadAllText($Path) | ConvertFrom-Json)))
	while ($left.Count) {
		$space, $node = $left.Pop()
		foreach ($child in $node.Children) { $out["$space,$($child.Key)"] = $child.Translation.Text }
		foreach ($sub in $node.Subnamespaces) { $left.Push(@("$space.$($sub.Namespace)".TrimStart("."), $sub)) }
	}
	$out
}

if (-not (Test-Path $EvoEditorCmd)) { exit 2 }
$languages = @(Get-Setting "Gather" "CulturesToGenerate" | Sort-Object)
foreach ($step in $steps) {
	if ("$languages" -ne "$(Get-Setting $step "CulturesToGenerate" | Sort-Object)") {
		"Game_$step.ini does not have the languages of Game_Gather.ini ($languages): press $step Text once in the dashboard, then run this again."
		exit 2
	}
}
$native = Get-Setting "Gather" "NativeCulture"
$foreign = @($languages | Where-Object { $_ -ne $native })

$stopped = $false
$known = @{}
foreach ($language in $foreign) {
	$archive = Join-Path $texts "$language\Game.archive"
	$po = Join-Path $texts "$language\Game.po"
	$known[$language] = New-Object "System.Collections.Generic.Dictionary[string,string]"
	if (-not (Test-Path $archive) -or -not (Test-Path $po)) { continue }
	$typed = Read-Archive $archive
	foreach ($key in $typed.Keys) { $known[$language][$key] = $typed[$key] }
	$onlyInPo = 0
	$differ = @()
	foreach ($entry in (Read-Po $po).GetEnumerator()) {
		$text = $entry.Value.Text
		$before = if ($typed.ContainsKey($entry.Key)) { $typed[$entry.Key] } else { "" }
		if (-not $text -or [string]::Equals($text, $before)) { continue }
		if ($before) { $differ += '  {0} : "{1}" in the dashboard, "{2}" in the .po' -f $entry.Key, $before, $text } else { $onlyInPo++ }
		$known[$language][$entry.Key] = $text
	}
	if (-not $differ) { continue }
	# Whichever was written last is the one somebody has just changed. Files that git has put there together are a few moments apart.
	if ((Get-Item $archive).LastWriteTimeUtc -le (Get-Item $po).LastWriteTimeUtc.AddSeconds(10)) {
		"${language}: the .po replaces what the dashboard holds."
		$differ
		continue
	}
	$stopped = $true
	"${language}: typed in the dashboard and not exported."
	$differ
	if ($onlyInPo) {
		"  The .po also has translations of its own ($onlyInPo), which Export Text would lose: write these lines in the .po instead, then run this again."
	} else {
		"  Press Export Text in the dashboard to keep them, or Import Text to go back to the .po, then run this again."
	}
}
if ($stopped) { exit 2 }

if (Test-Path $log) { Remove-Item $log }
foreach ($step in $steps) {
	"$step..."
	& $EvoEditorCmd $EvoProject "-run=GatherText" "-config=Config/Localization/Game_$step.ini" "-unattended" "-nopause" "-nosplash" "-stdout" *>> $log
	if ($LASTEXITCODE) {
		Get-Content $log | Select-String -Pattern "Error|Warning: .*Loc" | Select-Object -Last 40 | ForEach-Object { $_.Line }
		"$step has failed (full log: $log)"
		exit 2
	}
}

# Nothing leaves without a word: a text that lost its translation says the former one, a text that left the game is named.
$left = 0
foreach ($language in $foreign) {
	$written = Read-Po (Join-Path $texts "$language\Game.po")
	$missing = @($written.Keys | Where-Object { $written[$_].English -and -not $written[$_].Text })
	$gone = @($known[$language].Keys | Where-Object { -not $written.ContainsKey($_) })
	"${language}: $($written.Count) texts, $($missing.Count) left to translate, $($gone.Count) gone from the game"
	foreach ($key in $missing | Select-Object -First $shown) {
		$line = '  {0} : "{1}"' -f $key, $written[$key].English
		if ($known[$language].ContainsKey($key) -and $known[$language][$key]) { $line += ', was "{0}"' -f $known[$language][$key] }
		$line
	}
	if ($missing.Count -gt $shown) { "  ... and $($missing.Count - $shown) more, empty in Content/Localization/Game/$language/Game.po" }
	if ($gone) { "  gone: " + (($gone | Select-Object -First $shown) -join " ") }
	if ($gone.Count -gt $shown) { "  ... and $($gone.Count - $shown) more" }
	$left += $missing.Count
}
exit $(if ($left) { 1 } else { 0 })
