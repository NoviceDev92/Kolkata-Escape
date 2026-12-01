# R2 — Story Opening Revision, City Evacuation & Professor Sen Rescue (Progress)

**Scope:** Part 2 only (No weapons, enemy ground AI, Harvester boss, anchor-spires, car upgrades, Acts 2–4, or secret Vajra finale).

## Implemented Subsystems & Files

### 1. Narrative & Data Updates
- `data/missions_backup_part1.json`: Backup of previous `missions.json` (`DUMMY_M01`/`DUMMY_M02`) prior to M01 overhaul.
- `data/missions.json`: Replaced dummy opening objectives with **`M01_RESCUE_SEN`** (`M01 — Rescue Professor Sen`, Normal timer `300.0 s`, difficulty-scaled: Easy `450.0 s`, Hard `240.0 s`). Three linked steps:
  - `M01_S1` (`go_to` `professor_sen_home` in Ranikuthi)
  - `M01_S2` (`interact_npc` `prof_sen` via `E: CONTACT PROFESSOR SEN`)
  - `M01_S3` (`deliver` to `high_tension_lab` — `Signal Processing Laboratory — Prajukti Bhavan`)
- `data/mission_map.json`:
  - Added verified OSM Ranikuthi location `professor_sen_home` (`east_m: -1917.6, north_m: -1635.1`, beside Building `#87751` on two-way edge `#14556`).
  - Updated `high_tension_lab` to **Signal Processing Laboratory — Prajukti Bhavan** courtyard (`east_m: 26.0, north_m: 48.0`, outside all OSM polygons on JU Gate 2 Grand Avenue beside Building `#342`).
- `data/road_obstacles.json`: Created 5 verified road obstacles along/around M01 routes (`obs_bijoygarh_tree` `FallenTree` on Bijoygarh Main Road `[-655.5, -476.1]`, `obs_minapara_branches` `LargeBranches`, `obs_jadavpur_central_debris` `RoadDebris`, `obs_jadavpur_abandoned_van` `AbandonedVehicle`, `obs_jodhpur_crater` `CollapsedRoadSection`) with finite A* detours verified across `data/kolkata.json`.
- `data/dialogue.json`: Added same-morning & M01 scripts (`DLG_PHASE_A_CALL1`, `DLG_PHASE_C_CALL2`, `DLG_M01_START`, `DLG_M01_OBSTACLE_HINT`, `DLG_M01_SEN_CONTACT`, `DLG_M01_LAB_ARRIVAL`).
- `data/event_beats.json`: Added `BEAT_M01_BIJOYGARH_TREE`, `BEAT_M01_MINAPARA_STRIKE`, and `BEAT_M01_RANIKUTHI_FLEE`.
- `assets/story_intro/slides.json`: Removed `"after class"` / `"Another day"` ambiguity on `slide_03`/`slide_04` to keep everything on the same Friday `08:12 AM` morning.

### 2. Revised Same-Morning Opening & M01 State Machine (`GameManager`)
- `src/GameManager.h` / `src/GameManager.cpp`: Added `OpeningStage` (`StagePeacefulMorningCall1` -> `StageSkyFracture` -> `StageEmergencyCall2` -> `StageM01Active` -> `StageM01LabArrival` -> `StageM01Complete`), `timeBadgeText` (`08:12 AM — ATTACK DAY`), `cellNetworkUnavailable`, `phoneCallsDisabled`, `phoneCallActive`, `phoneCallStatus`, `showLabBenchReadout`, plus `onSkyFractureFinished()`, `triggerPhaseBSkyFracture()`, `beginM01RescueMission()`, `skipPhoneCallAndAdvance()`, and `dismissLabCompletion()`.
- `src/InvasionDirector.cpp`: Gated alien/beam/ship execution behind `m_gm->attackStarted()` in Story Mode so zero alien entities appear during Phase A (`08:12 AM`).

### 3. City-Wide Emergency Evacuation (`TrafficSystem`)
- `src/TrafficSystem.h` / `src/TrafficSystem.cpp`: Added `EmergencyState` (`EmergencyNormal`, `AttackBeginning`, `CityUnderAttack`, `EmergencyRecovery`).
  - During `AttackBeginning`/`CityUnderAttack`, active street pedestrians sprint into `PedFleeing` toward building entrances and enter `PedSheltered` (`shelteredPedestrians` increments while street pedestrians clear and normal spawning stops).
  - Existing traffic brakes (`VehBrakingPullOver`), pulls toward road curbs (`VehAbandoned` / `VehDisabled` subset), and cruising vehicle respawns halt (`activeMovingVehicles -> 0`, `stoppedEmergencyVehicles > 0`) while keeping navigable corridors open.

### 4. In-Car Road Obstruction & Winch Clearing (`RoadObstacleSystem`)
- `src/RoadObstacleSystem.h` / `src/RoadObstacleSystem.cpp` (registered in `CMakeLists.txt` and `src/main.cpp`):
  - Generates 5 procedural low-poly 3D obstacle geometries/instancings (`FallenTree`, `LargeBranches`, `RoadDebris`, `AbandonedVehicle`, `CollapsedRoadSection`), resolves twin/overlapping OSM edges against `MapData`, blocks vehicle penetration via `VehicleController::resolveStaticSegments` (`queryCollisionsNear`), and drives in-car front-bumper winch clearing (`HOLD E: CLEAR ...`) without exiting the vehicle.
  - Updates `MissionSystem::setDynamicBlockedEdges` and `Minimap::setBlockedEdges` dynamically when obstacles are loaded, reset, or winched aside.

### 5. Mission, Interaction & QML HUD Wiring
- `src/MissionSystem.h` / `src/MissionSystem.cpp`: Added per-step `interact_npc` support (`completeCurrentInteractStep`), `setDynamicBlockedEdges`, `setTimerPaused`, and `gate2Ave` inside `isCampusDrivewayPt`.
- `src/NpcTaskSystem.cpp`: Added `mission_npc:` `E`-key handling so pressing `E` near Professor Sen (`E: CONTACT PROFESSOR SEN`) plays his dialogue and boards him cleanly via `NpcSystem::commandBoardVehicle("prof_sen")`.
- `qml/Scene.qml` & `qml/OnFootNpcOverlay.qml`: Rendered 3D obstacles, retractable front-bumper winch cable (`#Cylinder`), `08:12 AM — ATTACK DAY` / `CELLULAR NETWORK UNAVAILABLE` HUD pill, Phone Call indicator, in-car Winch progress prompt (`HOLD E`), Signal Processing Lab telemetry panel, and clean M01 Complete dialog.

## Preserved Systems
- Reused `IncidentPlayer` (`incident_timeline.json` / ring buffer) for Phase B sky fracture without replacing it.
- Preserved Explore Map (`startExploreMap` resets traffic to `EmergencyNormal` and restores undamaged baseline) and isolated Street Racing mode (`--test-race-v2`).
