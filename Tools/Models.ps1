# Brings the models made in Blender into Unreal, without exporting nor importing anything by hand: every .blend of Tools/Art/Blender/animaux, arbres and decors that changed
# is checked, made ready, imported and saved, with its materials and pictures. The .blend files are never written, a model that did not change is left alone, and one that
# would not look right is refused. With the editor open on this project, the editor does it: two programs cannot write the same assets. Exit code 1: refused or failed.
# Docs/Art/PASSAGE.md.
. "$PSScriptRoot\EvoEnv.ps1"
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$work = Join-Path $EvoRoot "Intermediate\Models"
$report = Join-Path $work "report.txt"
$asked = Join-Path $work "asked.txt"
$log = Join-Path $EvoLogs "models.log"
New-Item -ItemType Directory -Force $work | Out-Null
Remove-Item $report, $asked -ErrorAction SilentlyContinue

$editor = Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" |
    Where-Object { $_.CommandLine -and $_.CommandLine.Replace("/", "\") -match [regex]::Escape($EvoProject) -and $_.CommandLine -notmatch " -(game|run=|unattended)" } | Select-Object -First 1
if ($editor) {
    "Unreal est ouvert : il met ses modèles à jour lui-même..."
    Set-Content $asked "models"
    $told = $false
    $start = Get-Date
    while (-not (Test-Path $report)) {
        Start-Sleep -Milliseconds 300
        if (-not (Get-Process -Id $editor.ProcessId -ErrorAction SilentlyContinue)) { "Unreal s'est fermé avant la fin. Relancer la commande."; Remove-Item $asked -ErrorAction SilentlyContinue; exit 1 }
        if (-not $told -and (Test-Path $asked) -and ((Get-Date) - $start).TotalSeconds -gt 15) {
            "Il est occupé (une partie en cours ?). La mise à jour partira dès qu'il sera libre. Ctrl+C pour renoncer."
            $told = $true
        }
    }
}
else {
    "Contrôle des fichiers de Blender et import dans Unreal..."
    & $EvoEditorCmd $EvoProject "-run=EvoModels" "-unattended" "-nopause" "-nosplash" "-nullrhi" "-NoSound" "-stdout" *> $log
}
if (-not (Test-Path $report)) {
    "Unreal s'est arrêté sans rien dire. Le projet est-il compilé (Tools\Build.ps1) ? Journal : $log"
    exit 1
}
$lines = Get-Content $report -Encoding UTF8
$lines
if ($lines -match "^(REFUSÉ|ERREUR)") { exit 1 }
exit 0
