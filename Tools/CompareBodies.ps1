# Compares the fixed bodies of two witness archives (evo.WitnessBodies): every column of the reference bodies.csv must
# hold the same value in the other one (columns added later are listed, not judged), and joints.csv must be identical.
#   .\Tools\CompareBodies.ps1 Tools\Fixtures\Witness\7A 7B-1
# The second argument is an archive name in Saved\Witness or a folder; exit 1 on any difference.
param([Parameter(Mandatory)][string]$Reference, [Parameter(Mandatory)][string]$Other)
. "$PSScriptRoot\EvoEnv.ps1"
function Resolve-Archive([string]$Name) {
	foreach ($candidate in @($Name, (Join-Path $EvoRoot $Name), (Join-Path $EvoRoot "Saved\Witness\$Name"), (Join-Path $EvoRoot "Saved\Witness\$Name\witness_bodies"))) {
		if (Test-Path (Join-Path $candidate "bodies.csv")) { return (Resolve-Path $candidate).Path }
	}
	# Witness.ps1 archives the CSV files of evo.WitnessBodies in Saved\Witness\bodies.
	$bodies = Join-Path $EvoRoot "Saved\Witness\bodies"
	if ($Name -and (Test-Path (Join-Path $bodies "bodies.csv"))) { return $bodies }
	throw "No bodies.csv for '$Name'"
}
$a = Resolve-Archive $Reference
$b = Resolve-Archive $Other
$ra = Import-Csv (Join-Path $a "bodies.csv")
$rb = Import-Csv (Join-Path $b "bodies.csv")
$colsA = $ra[0].PSObject.Properties.Name
$colsB = $rb[0].PSObject.Properties.Name
$added = $colsB | Where-Object { $colsA -notcontains $_ }
$missing = $colsA | Where-Object { $colsB -notcontains $_ }
$diffs = 0
if ($ra.Count -ne $rb.Count) { "Rows: $($ra.Count) vs $($rb.Count)"; $diffs++ }
$index = @{}
foreach ($row in $rb) { $index["$($row.archetype)|$($row.case)"] = $row }
foreach ($row in $ra) {
	$key = "$($row.archetype)|$($row.case)"
	$match = $index[$key]
	if (-not $match) { "Missing body $key"; $diffs++; continue }
	foreach ($col in $colsA) {
		if ($missing -contains $col) { continue }
		if ($row.$col -ne $match.$col) {
			if ($diffs -lt 40) { "{0} {1}: {2} -> {3}" -f $key, $col, $row.$col, $match.$col }
			$diffs++
		}
	}
}
# Same text whatever the line endings (git checks the fixtures out with CRLF, the game writes LF).
$jointsSame = ((Get-Content (Join-Path $a "joints.csv")) -join "`n") -ceq ((Get-Content (Join-Path $b "joints.csv")) -join "`n")
if (-not $jointsSame) { "joints.csv differs"; $diffs++ }
if ($missing) { "Columns gone: $($missing -join ', ')"; $diffs++ }
if ($added) { "Columns added (not judged): $($added -join ', ')" }
"{0} bodies, {1} reference columns compared, joints {2}: {3}" -f $ra.Count, ($colsA.Count - $missing.Count), ($(if ($jointsSame) { "identical" } else { "different" })), ($(if ($diffs -eq 0) { "IDENTICAL" } else { "$diffs DIFFERENCES" }))
exit [int]($diffs -ne 0)
