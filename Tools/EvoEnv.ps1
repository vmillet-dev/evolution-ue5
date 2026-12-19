# Shared paths for the Evolution tool scripts. Override the engine location with $env:UE_ROOT.
$EvoRoot = Split-Path -Parent $PSScriptRoot
$EvoProject = Join-Path $EvoRoot "evolution.uproject"
$EvoEngine = if ($env:UE_ROOT) { $env:UE_ROOT } else { Join-Path $env:USERPROFILE "Epic Games\UE_5.9" }
$EvoEditor = Join-Path $EvoEngine "Engine\Binaries\Win64\UnrealEditor.exe"
$EvoEditorCmd = Join-Path $EvoEngine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$EvoLogs = Join-Path $EvoRoot "Saved\Logs\Tools"
New-Item -ItemType Directory -Force $EvoLogs | Out-Null
if (-not (Test-Path $EvoEditor)) { Write-Warning "Unreal Engine not found at $EvoEngine (set `$env:UE_ROOT)" }
