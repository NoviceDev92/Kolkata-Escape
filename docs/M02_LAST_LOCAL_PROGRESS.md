# Part 3 — M02: The Last Local — Implementation Progress

## Summary
Implemented the playable story mission **M02 — The Last Local** (`M02_THE_LAST_LOCAL`) continuing directly on the same Friday morning from `M01_RESCUE_SEN` at the Prajukti Bhavan Signal Processing Laboratory without replaying the 8:12 AM opening or sky-fracture sequence. Cellular communications remain disabled (`cellNetworkUnavailable = true`, `phoneCallsDisabled = true`).

## Implemented Components

### 1. Narrative Data & Configuration (`data/`)
- **`data/missions.json`**: Added `M02_THE_LAST_LOCAL` (`time_limit_sec: 420`, `requires_interact: true`) with four sequential steps:
  - `M02_S1`: Drive to `jadavpur_station` via emergency local radio.
  - `M02_S2`: Station disaster rescue (`station_rescue`, jammed outer gate, Mira trauma care, EMU evacuation).
  - `M02_S3`: Recover independent railway backup signal recording at `jadavpur_station_control` (`download_signal`).
  - `M02_S4`: Escape drive back to `ju_shelter` (`JU Gate 3 Emergency Shelter`).
- **`data/mission_map.json`**: Added `jadavpur_station_control` (`east_m: 356.0, north_m: -175.0`).
- **`data/road_obstacles.json`**: Added M02 obstacles `obs_m02_approach_branches` (clearable `LargeBranches`, edges `[131, 158]`), `obs_m02_escape_debris` (clearable `RoadDebris`, edges `[12839, 42559]`), and `obs_m02_escape_abandoned` (non-clearable `AbandonedVehicle`, edge `[42567]`).
- **`data/npc_tasks.json`**: Added `TASK_M02_OPEN_GATE` (`2.2 s`), `TASK_M02_TREAT_INJURED` (`6.0 s`, `requiredNpc: "mira"`, `targetNpcId: "st_injured"`), `TASK_M02_EVAC_TRAIN` (`2.4 s`), and `TASK_M02_DOWNLOAD_SIGNAL` (`8.0 s`).
- **`data/cutscenes.json`**: Added `CS_KAELVOR_BROADCAST` (`12.6 s` camera pan upward from Platform 1 signal console to the sky broadcast over Jadavpur Station).
- **`data/dialogue.json`**: Added `DLG_M02_LAB_DISCOVERY`, `DLG_M02_STATION_ARRIVE`, `DLG_M02_PASSENGERS_TREATED`, `DLG_M02_SIGNAL_DOWNLOADED`, `DLG_KAELVOR_BROADCAST`, `DLG_M02_ESCAPE_START`, `DLG_M02_GOPAL_INTRO`, `DLG_M02_SHELTER_END`.
- **`data/event_beats.json`**: Added `BEAT_M02_APPROACH_BRANCHES`, `BEAT_M02_ESCAPE_FLYBY`, `BEAT_M02_ESCAPE_STRIKE`.

### 2. Core C++ Subsystems (`src/`)
- **`GameManager` (`src/GameManager.h`, `src/GameManager.cpp`)**:
  - Extended `OpeningStage` enum with `StageM02LabDiscovery (7)` through `StageM02Complete (14)` and added `setM02Systems(RailwaySystem*, AlienFleet*)`.
  - Enforced real 4-seat cabin capacity (`mira`, `st_injured`, `st_pax_1`, `st_pax_2`), placing the overflow passenger (`st_pax_3`) safely at the visible Safe Assembly Point (`m_assemblyPointPos`).
  - Added shelter arrival reunion logic: all 4 car passengers alight as `Safe`, `GateController::forceCloseAndLock()` seals JU Gate 3, Prof. Sen walks along the internal JU campus avenue (`-95, -152 -> -86, -172`), Gopal introduces shelter reinforcement (`DLG_M02_GOPAL_INTRO`), and `StageM02Complete` marks `m03Available = true` without auto-starting M03.
  - Added full M02 state persistence in `saveCurrentSlot()` / `continueSlot()`.
- **`RailwaySystem` (`src/RailwaySystem.h`, `src/RailwaySystem.cpp`)**:
  - Added `triggerM02StationDisaster()` and `clearM02StationDisaster()` plus `stationLocalToWorld()`.
- **`VfxSystem` (`src/VfxSystem.h`, `src/VfxSystem.cpp`)**:
  - Added procedural `warlordHologramGeo` (obsidian-and-gold armored Kael-Vor bust scaled ~60 m in `Scene.qml`) and `signalConsoleGeo`.
- **`NpcTaskSystem` & `NpcSystem` (`src/NpcTaskSystem.*`, `src/NpcSystem.*`)**:
  - Added `Hold [E]` 8.0 s signal console download with early-release cancellation and permanent non-repeatable guard (`signalRecordingRecovered`), `relocateTaskWorld()`, `safeAssemblyCount()`, and JSON save/load reconstruction for dynamically spawned station NPCs (`st_*`).
- **`NavigationSystem` (`src/NavigationSystem.cpp`)**:
  - Excluded erroneous overlapping OSM water polygon (`W202`) inside `RailwaySystem::isPointInJadavpurSite()` and widened Jadavpur Station plaza walkability radius to `54.0 m` so station NPCs walk cleanly across the forecourt, Safe Assembly Point, and Platform 1.
- **`GateController` (`src/GateController.*`)**: Added `forceCloseAndLock()`.

### 3. Visuals & HUD (`qml/Scene.qml`)
- Added 3D Platform 1 Signal Control Console, Jammed Access Gate, Safe Assembly Point beacon pad, and pulsing ~60 m Kael-Vor sky hologram (`m02StationAndHologramNode`).
- Added HUD overlays for `HOLD [E]: DOWNLOAD SIGNAL RECORDING`, cabin capacity (`CAR SEATS: X/4`) + `ASSEMBLY SAFE`, Shelter Waveform Analysis card, `NEXT: M02 — THE LAST LOCAL` button on `m01VictoryOverlay`, and non-overlapping top-right `attackDayTimeBadge` vs Railway schedule box.

## Boundaries Preserved
- Part 1 character/NPC systems, Part 2 same-morning opening & M01, Explore Map, and Street Racing (`src/racemode/`, `qml/racemode/`, `shaders/racemode/`, `data/race/`) remain isolated and intact.
- No player weapons, enemy ground combat, boss fights, Veil destruction, Acts 2–4, or secret finale features were added.
