# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

"Evolution" (working title): a god game / evolution sandbox on a small spherical hex planet, built with
Unreal Engine 5.9 (launcher install, `%USERPROFILE%\Epic Games\UE_5.9`, override with `$env:UE_ROOT`).
The player shapes the environment (terrain, water, climate, catastrophes) and creatures evolve by natural
selection. Player-facing description: `README.md` (French).

Ground rule from the owner: **all logic lives in C++, every class is wrapped by a Blueprint / Widget
Blueprint / DataAsset** so tuning, meshes, materials and layouts can be changed in the editor without
touching C++. Keep that split when adding features: expose tunables as `EditAnywhere` UPROPERTYs on data
assets or BP-wrapped classes, and visuals as swappable assets.

## Commands (PowerShell, from the repo root)

```powershell
.\Tools\Build.ps1                                   # compile evolutionEditor (editor must be closed)
.\Tools\BuildContent.ps1                            # generate missing assets (keeps existing ones)
.\Tools\BuildContent.ps1 "-Force -Only=Materials"   # regenerate some categories, overwriting them
.\Tools\BuildContent.ps1 "-Inspect"                 # dump generated widget trees / class refs
.\Tools\RunGame.ps1                                 # play standalone (L_Planet)
.\Tools\RunGame.ps1 -Script Tools\Scripts\smoke.txt # scripted run: logs + screenshots, then quits
.\Tools\Localize.ps1                                # gather texts, import fr PO, compile .locres
```

- Logs: `Saved/Logs/Tools/*.log`. Script screenshots: `Saved/Screenshots/Evolution/*.png`.
- `-Only=` categories: `Meshes,Textures,Materials,Effects,Data,Widgets,Blueprints,Maps,Settings`.
- There are no unit tests. Verification = scripted runs (`Tools/Scripts/*.txt`: console commands plus
  `wait <seconds>` lines) and the headless balance bench `evo.Bench <seeds> <minutes>` (see
  `Tools/Scripts/bench.txt`, `balance.txt`). Check `LogEvolution` lines in the game log.
- Dev console commands (`Source/evolution/Debug/EvoDevSubsystem.cpp`): `evo.Stats`, `evo.Skip <s>`,
  `evo.Speed`, `evo.Camera <dist> <lat> <lon>`, `evo.ViewHerd`, `evo.Follow`, `evo.Power <slot> <lat> <lon> <n>`,
  `evo.Heatmap <mode>`, `evo.Select <slot>`, `evo.Drift`, `evo.CoolHerd`, `evo.Shot <name>`, `evo.Quit`.
- Git Bash mangles `/Game/...` arguments: launch the game/commandlets from PowerShell.

## Generated content (important)

Almost every asset under `Content/` is produced by the editor commandlet `EvoBuildContent`
(`Source/evolutionEditor/Private/`): meshes and SDF icons (`EvoMeshTextureBuilder.cpp`), materials built
node by node with Custom HLSL (`EvoMaterialBuilder.cpp`), data assets / input / powers / levels / gameplay
BPs / maps / project settings (`EvoDataBuilder.cpp`), Widget Blueprint designer trees
(`EvoWidgetBuilder.cpp`). Consequences:

- Changing a default in a builder does nothing until that category is regenerated with `-Force -Only=...`.
- `-Force` overwrites the assets of that category: the owner may have edited BPs/WBPs/DataAssets by hand.
  Prefer regenerating only the categories you changed; never `-Force` everything casually.
- Widget C++ classes use `BindWidget` names; the WBP trees in `EvoWidgetBuilder.cpp` must create widgets
  with exactly those names. HUD child widget instances need their class refs (EntryClass, ...) set
  explicitly on the instance, CDO defaults are lost on regeneration.
- Procedural mesh components derive from `UEvoGeneratedMeshComponent`, which strips geometry from saved
  packages (maps would otherwise weigh ~80 MB). Geometry must always be rebuilt at load/BeginPlay.

## Architecture (Source/evolution)

- **Simulation** (`Simulation/`): `UEvoSimulationSubsystem` (UTickableWorldSubsystem) owns the whole
  model: fixed timestep (10 steps/s game time, x1/x10/x100, frame budget), seeded `FRandomStream`,
  structure-of-arrays cell layers (altitude, temperature, humidity, plants...) and compact creature
  structs (no actor per creature). Split across `EvoSimulationSubsystem.cpp` (lifecycle, API, snapshot),
  `EvoSimulationClimate.cpp`, `EvoSimulationCreatures.cpp`, `EvoSimulationStats.cpp` (species stats,
  history curves). Tuning in `UEvoSimulationConfig` (DataAsset), biomes in `UEvoBiomeSet`.
  `RunHeadless` drives the bench. The rest of the game only reads it or calls its API.
- **Planet / display** (`Planet/`): `FEvoHexGrid` (geodesic hex grid, icosahedron subdivision n=16 →
  2562 cells, CSR neighbours, analytic picking), `EvoPlanetGenerator` (relief noise), `AEvoPlanet`
  (BP_Planet) converts sim state into visuals through components: terrain (flat-shaded fans, vertex
  colours linear, heatmaps), water/atmosphere spheres, vegetation and creatures as instanced static
  meshes with per-instance custom data, clouds, brush preview. `AEvoSkyEnvironment`: sun, day cycle,
  sky, post process, `MPC_Planet`.
- **Genetics** (`Genetics/`): `FEvoGenome` + `UEvoGenomeConfig` (gene definitions, mutation, genome →
  stats).
- **Powers** (`Powers/`): `UEvoPowerDefinition` DataAssets (cost, radius, effect, FX class),
  `UEvoPowerSubsystem` (divine energy, execution, undo), `AEvoPowerEffect` FX actors (BP_FX_*).
- **Objectives / narrative**: `UEvoLevelDefinition` (seed, planet params, instanced objectives, hints),
  `UEvoObjectiveSubsystem`, `UEvoJournalSubsystem` (auto-written event log).
- **Core**: game instance (menu/new game/continue/language), game modes, orbit camera pawn, player
  controller (Enhanced Input via `UEvoInputConfig`), `UEvoProjectSettings` (Project Settings > Game >
  Evolution: default data assets).
- **UI**: `UEvoUserWidget` base + one C++ class per widget, layout entirely in `WBP_*`.
- **Save**: versioned `FEvoSimulationSnapshot` in `UEvoSaveGame`, `UEvoSaveSubsystem` (autosave).

## Conventions and pitfalls

- User-facing text: `LOCTEXT`/`NSLOCTEXT` only (en native, fr translated in
  `Content/Localization/Game/fr/Game.po`, then `.\Tools\Localize.ps1`).
- Procedural triangles: UE front faces need geometric `cross(B-A, C-A)` pointing away from the viewer.
- Vertex colours are written linear with `bSRGBConversion = false`.
- Simulation must stay deterministic for a given seed (use the subsystem's random stream, never
  `FMath::Rand` in sim code). Bump the snapshot version when the saved layout changes.
- Engine module deps are in `evolution.Build.cs` (ProceduralMeshComponent, EnhancedInput, UMG,
  DeveloperSettings). The editor module must keep `LoadingPhase: Default` so the commandlet is found.
