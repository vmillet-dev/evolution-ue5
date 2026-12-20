# Freezes witnesses: runs scripts one after the other and archives everything each one produced (RunGame.ps1 reuses
# game.log and deletes the previous screenshots) in Saved\Witness\<Name>, with the conditions of the run.
#   .\Tools\Witness.ps1 -Name 7A-avant
#   .\Tools\Witness.ps1 -Name 7A-apres -Scripts bench_witness
# Compare the benches of two archives (biology only, costs ignored): .\Tools\CompareBench.ps1 7A-avant 7A-apres
param([Parameter(Mandatory)][string]$Name, [string[]]$Scripts = @("bench_witness", "skeleton", "render_check"), [int]$Timeout = 1800)
. "$PSScriptRoot\EvoEnv.ps1"
$out = Join-Path $EvoRoot "Saved\Witness\$Name"
$bench = Join-Path $EvoRoot "Saved\Bench"
$shots = Join-Path $EvoRoot "Saved\Screenshots\WindowsEditor\Evolution"
New-Item -ItemType Directory -Force $out | Out-Null
$others = @(Get-Process UnrealEditor -ErrorAction SilentlyContinue).Count
$version = Get-Content (Join-Path $EvoEngine "Engine\Build\Build.version") -Raw | ConvertFrom-Json
$conditions = [ordered]@{
	date = (Get-Date -Format "yyyy-MM-dd HH:mm")
	revision = (git -C $EvoRoot rev-parse --short HEAD)
	modified = @(git -C $EvoRoot status --porcelain --untracked-files=no).Count
	engine = "$($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion) CL $($version.Changelist)"
	cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name.Trim()
	# The card the game renders on, as the engine reported it in its last log (a PC may also have an integrated one).
	gpu = ""
	memoryGB = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB)
	windows = [Environment]::OSVersion.Version.ToString()
	resolution = "1600x900, offscreen"
	otherEditorsOpen = $others
	# Git blob of every data asset: which settings the numbers belong to.
	assets = [ordered]@{}
	runs = @()
}
foreach ($line in (git -C $EvoRoot ls-files -s -- Content/Data Content/Art)) {
	$part = $line -split "\s+", 4
	$conditions.assets[$part[3]] = $part[1].Substring(0, 12)
}
foreach ($script in $Scripts) {
	$start = Get-Date
	& (Join-Path $PSScriptRoot "RunGame.ps1") -Script (Join-Path $PSScriptRoot "Scripts\$script.txt") -Offscreen -Timeout $Timeout | Out-Null
	$dir = Join-Path $out $script
	if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
	New-Item -ItemType Directory -Force $dir | Out-Null
	$log = Join-Path $EvoLogs "game.log"
	Copy-Item $log $dir
	if (Test-Path $bench) { Get-ChildItem $bench -Filter *.csv | Where-Object { $_.LastWriteTime -ge $start } | Sort-Object Name | Copy-Item -Destination $dir }
	if (Test-Path $shots) { Get-ChildItem $shots -Filter *.png | Copy-Item -Destination $dir }
	if (Select-String -Path $log -Pattern "Chosen D3D12 Adapter" -Quiet) {
		$adapter = [int]((Select-String -Path $log -Pattern "Chosen D3D12 Adapter Id = (\d+)" | Select-Object -First 1).Matches.Groups[1].Value)
		$conditions.gpu = (Select-String -Path $log -Pattern "Found D3D12 adapter ${adapter}: (.+?) \(" | Select-Object -First 1).Matches.Groups[1].Value
	}
	$ended = @(Select-String -Path $log -Pattern "Script> evo.Quit").Count -gt 0
	$bad = @(Select-String -Path $log -Pattern "LogEvolution.*FAILED|Assertion failed|Fatal error|Ensure condition failed|MISMATCH").Count
	$conditions.runs += [ordered]@{ script = $script; seconds = [math]::Round(((Get-Date) - $start).TotalSeconds); finished = $ended; failures = $bad }
	"{0}: {1} s, finished={2}, failures={3}" -f $script, $conditions.runs[-1].seconds, $ended, $bad
}
$conditions | ConvertTo-Json -Depth 5 | Out-File (Join-Path $out "conditions.json") -Encoding utf8
"Archived in $out"
