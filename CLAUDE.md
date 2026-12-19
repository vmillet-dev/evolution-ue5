# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

"Evolution" (working title): a god game / evolution sandbox on a small spherical hex planet, built with
Unreal Engine 5.9 (launcher install, `%USERPROFILE%\Epic Games\UE_5.9`, override with `$env:UE_ROOT`).
The player shapes the environment (terrain, water, climate, catastrophes, predators) and creatures evolve
by natural selection and split into new species. Player-facing description: `README.md` (French).

Ground rules from the owner:
- **All logic lives in C++, every class is wrapped by a Blueprint / Widget Blueprint / DataAsset** so
  tuning, meshes, materials and layouts can be changed in the editor without touching C++. Expose
  tunables as `EditAnywhere` UPROPERTYs on data assets or BP-wrapped classes, visuals as swappable assets.
- Favour modularity: new genes, environment factors, species kinds, powers and flora must be addable as
  data (or a small Blueprint), not by editing simulation code.
- Gameplay should stay playful but coherent with evolution (trade-offs, selection pressures).
- Commit regularly (git + LFS for `.uasset`/`.umap`).

## Commands (PowerShell, from the repo root)

```powershell
.\Tools\Build.ps1                                   # compile evolutionEditor (editor must be closed)
.\Tools\BuildContent.ps1                            # generate missing assets (keeps existing ones)
.\Tools\BuildContent.ps1 "-Force -Only=Materials"   # regenerate some categories, overwriting them
.\Tools\BuildContent.ps1 "-Inspect"                 # dump generated widget trees / class refs
.\Tools\RunGame.ps1                                 # play standalone (L_Planet)
.\Tools\RunGame.ps1 -Script Tools\Scripts\smoke.txt # scripted run: logs + screenshots, then quits
.\Tools\Localize.ps1                                # gather texts, import fr PO, compile .locres
node Tools/Localization/apply_po.js Content/Localization/Game/fr/Game.po Tools/Localization/translations_fr_v1.json Tools/Localization/translations_fr_v2.json
```

- Logs: `Saved/Logs/Tools/*.log`. Script screenshots: `Saved/Screenshots/WindowsEditor/Evolution/*.png`.
- `-Only=` categories: `Meshes,Textures,Materials,Effects,Data,Widgets,Blueprints,Maps,Settings`.
- There are no unit tests. Verification = scripted runs (`Tools/Scripts/*.txt`: console commands plus
  `wait <seconds>` lines; `features.txt` tours flora, herds, predators and heatmaps) and the headless bench
  `evo.Bench <seeds> <minutes> [predatorMinute]` (`bench.txt`, `bench_predators.txt`, `balance.txt`).
  Read the `LogEvolution` lines of the game log. The "LogAutomationTest: Condition failed" lines at
  startup come from an engine self-test (UnifiedErrorTest) running under the French culture, not from us.
- Dev console commands (`Source/evolution/Debug/EvoDevSubsystem.cpp`): `evo.Stats`, `evo.Skip <s>`,
  `evo.Speed`, `evo.Camera <dist> <lat> <lon>`, `evo.ViewHerd`, `evo.Follow`, `evo.Power <slot> <lat> <lon> <n>`,
  `evo.Heatmap <layer index>`, `evo.Select <slot>`, `evo.Drift`, `evo.CoolHerd`, `evo.Predators [n]`,
  `evo.Shot <name>`, `evo.Quit`.
- Translations: every new LOCTEXT needs an entry in `Tools/Localization/translations_fr_v2.json`; then run
  Localize, apply_po, Localize again (the last GatherText step re-exports the PO from the archive).
- Git Bash mangles `/Game/...` arguments: launch the game/commandlets from PowerShell.

## Generated content (important)

Almost every asset under `Content/` is produced by the editor commandlet `EvoBuildContent`
(`Source/evolutionEditor/Private/`): meshes and SDF icons (`EvoMeshTextureBuilder.cpp`), materials built
node by node with Custom HLSL (`EvoMaterialBuilder.cpp`), input / FX / gameplay BPs / maps / project
settings (`EvoDataBuilder.cpp`), genes / environment factors / archetypes / creature visual sets / flora /
powers / levels (`EvoGameplayDataBuilder.cpp`), Widget Blueprint designer trees (`EvoWidgetBuilder.cpp`).
Consequences:

- Changing a default in a builder does nothing until that category is regenerated with `-Force -Only=...`.
- `-Force` deletes and recreates the whole folder of that category: the owner may have edited
  BPs/WBPs/DataAssets by hand. Regenerate only the categories you changed; never `-Force` everything casually.
- Data assets only store values that differ from the C++ defaults: changing a C++ default updates every
  asset that never overrode it; values set explicitly by a builder need their category regenerated.
- Widget C++ classes use `BindWidget` names; the WBP trees in `EvoWidgetBuilder.cpp` must create widgets
  with exactly those names. HUD child widget instances need their class refs (EntryClass, GeneBarClass,
  ModeButtonClass, ...) set explicitly on the instance; CDO defaults are lost on regeneration.
- Procedural mesh components derive from `UEvoGeneratedMeshComponent`, which strips geometry from saved
  packages (maps would otherwise weigh ~80 MB). Geometry must always be rebuilt at load/BeginPlay.
- Instanced meshes for creature parts, flora types and flocks are created at runtime (transient) from the
  data assets; BP_Planet only holds the logic components.

## Architecture (Source/evolution)

- **Simulation** (`Simulation/`): `UEvoSimulationSubsystem` (UTickableWorldSubsystem) owns the whole model:
  fixed timestep (10 steps/s game time, x1/x10/x100, frame budget), seeded `FRandomStream`,
  structure-of-arrays cell layers (altitude, temperature, humidity, plants, fertility, mutation boost,
  one value + offset layer per environment factor) and compact creature structs (no actor per creature).
  Split across `EvoSimulationSubsystem.cpp` (lifecycle, queries, commands), `EvoSimulationClimate.cpp`
  (climate, plants, factor layers), `EvoSimulationCreatures.cpp` (metabolism, grazing, hunting, fleeing,
  litters; per-step cell lists), `EvoSimulationStats.cpp` (species stats, history, speciation, snapshot).
  Global tuning in `UEvoSimulationConfig`, biomes in `UEvoBiomeSet`. `RunHeadless` drives the bench. The
  rest of the game only reads it or calls its commands (BlueprintCallable `Change*`, `CullCreatures`...).
- **Genetics** (`Genetics/`): `FEvoGenome` holds 16 gene slots; `UEvoGenomeConfig::Genes` decides which gene
  lives in which slot. Look genes up by name (`FindGene`), never hard-code indices (the first six keep
  their order for version 1 saves). Built-in formulas (size, speed, vision, metabolism, fertility,
  defense) find their gene through the core gene names of the config.
- **Environment** (`Environment/`): `UEvoEnvironmentFactor` instanced objects listed in
  `UEvoSimulationConfig::EnvironmentFactors` (temperature, humidity, altitude, custom; max 8). Each fills a
  cell layer (`ComputeLayer`, Blueprint-overridable `ComputeCellValue`), defines a gene-driven comfort
  range (`FEvoGeneEffect` lists), stress costs, avoidance weight, death cause names and its heatmap.
  Death causes: fixed `EEvoDeathCause` values, then two per factor (`EvoDeath::Environment`).
- **Creatures** (`Creatures/`): `UEvoSpeciesArchetype` (diet, `FEvoCreatureTuning`, predation, founder
  genes, visuals) listed in `UEvoSimulationConfig::Archetypes`; species store the archetype index and Id
  (saves resolve by Id). `UEvoCreatureRendererComponent` turns `UEvoCreatureVisualSet` parts (hierarchy,
  gene scale drivers, visibility genes, procedural animations) into instanced meshes, and can swap
  creatures near the camera for pooled `AEvoCreatureActor` Blueprints.
- **Planet / display** (`Planet/`): `FEvoHexGrid` (geodesic hex grid, n=16 → 2562 cells, CSR neighbours,
  analytic picking), `EvoPlanetGenerator` (relief noise), `AEvoPlanet` (BP_Planet) converts sim state into
  visuals: subdivided flat-shaded terrain with blended vertex colours (linear) and heatmaps, water and
  atmosphere spheres, flora (`UEvoVegetationComponent` + `UEvoFloraSet`: layered slots per cell, biome
  shares), decorative wildlife (`UEvoAmbientLifeComponent`), creatures, clouds, brush preview. Heatmaps are
  an index into `UEvoSimulationSubsystem::GetHeatmapLayers()`. `AEvoSkyEnvironment`: sun, day cycle, sky,
  post process, `MPC_Planet`.
- **Powers** (`Powers/`): `UEvoPowerDefinition` DataAssets (display, cost, brush, FX) run a list of
  instanced `UEvoPowerAction`s (`EvoPowerAction.h`: altitude, temperature, humidity, plants, fertility,
  factor offsets, mutation boost, epidemic, cull, feed, introduce species, impact, journal entry).
  `UEvoPowerSubsystem`: divine energy, delayed impacts, terraform undo, victim counts.
- **Objectives / narrative**: `UEvoLevelDefinition` (seed, planet params, initial species with archetype,
  instanced objectives, powers in hotkey order 1..9 then 0, hints), `UEvoObjectiveSubsystem`,
  `UEvoJournalSubsystem` (species, speciation, predators, adaptations, dangers).
- **Core**: game instance (menu/new game/continue/language), game modes, orbit camera pawn, player
  controller (Enhanced Input via `UEvoInputConfig`), `UEvoProjectSettings` (Project Settings > Game >
  Evolution: default data assets).
- **UI**: `UEvoUserWidget` base + one C++ class per widget, layout entirely in `WBP_*`; lists built from
  data use small widgets (`WBP_GeneBar`, `WBP_ChoiceButton`, `WBP_PowerButton`).
- **Save**: versioned `FEvoSimulationSnapshot` (v2: factor offsets, mutation layer, archetype ids) in
  `UEvoSaveGame`, `UEvoSaveSubsystem` (autosave).

## Conventions and pitfalls

- User-facing text: `LOCTEXT`/`NSLOCTEXT` only (en native, fr translated, see Commands).
- Procedural triangles: UE front faces need geometric `cross(B-A, C-A)` pointing away from the viewer.
- Vertex colours are written linear with `bSRGBConversion = false`.
- Simulation must stay deterministic for a given seed (use the subsystem's random stream, never
  `FMath::Rand` in sim code). Bump the snapshot version when the saved layout changes.
- UHT refuses Blueprint exposure of static arrays (`float X[8]`): keep them `EditAnywhere` only.
- Engine module deps are in `evolution.Build.cs` (ProceduralMeshComponent, EnhancedInput, UMG,
  DeveloperSettings). The editor module must keep `LoadingPhase: Default` so the commandlet is found.
