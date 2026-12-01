# Last Road Out: Kolkata Escape — Part 1 Character, NPC & Navigation Architecture

## 1. Subsystem Isolation & Integration Philosophy
- **Protagonist Identity:** Uses **Ramesh** (`characterId = "ramesh"`, `displayName = "Ramesh"`) aligned with `Act0System`, `data/act0.json`, and `docs/GAME_DESIGN.md`.
- **Protected Intro & Existing Modes:** `StoryIntro` (`StorySlidePlayer`, `IncidentPlayer`, `CinematicPlayer`), `Act0System`, Explore Map, and Street Racing (`src/racemode/`, `qml/racemode/`) are preserved untouched. Exiting the vehicle on foot is gated cleanly so it does not bypass `Act0System` while `act0System.active` is true.
- **Reused Infrastructure:** `NavigationSystem` queries `MapLoader`, `ElevationSystem`, `CampusBuilder`, and `StreetFurniture` directly; `NpcTaskSystem` integrates directly with `MissionSystem::resolveLocationCoords`, `DialogueSystem`, `VehicleController`, and `VfxSystem`.

## 2. Core C++ Subsystems
- **`NavigationSystem` (`src/NavigationSystem.h`, `src/NavigationSystem.cpp`):**
  - Sparse `32 m x 32 m` LRU-cached 1 m grid (`kChunkSize = 32`, `kMaxCachedChunks = 192`).
  - Dual navigation layers: `layer 0` (ground roads, footpaths, parks, campus plaza; building/water/wall exclusions) and `layer 1` (elevated flyover decks and ramps linked via `CellTransition` cells).
  - Elevation-aware A* `findPath`, circle obstacle push `resolveCirclePush`, dynamic task obstacle toggles (`setDynamicObstacle`), and `F15` live debug geometry mesh (`debugGeometry`).
- **`PlayerCharacter` (`src/PlayerCharacter.h`, `src/PlayerCharacter.cpp`):**
  - Camera-relative third-person movement (`WASD`), `Shift` sprint, `Space` jump & gravity/ground clamping, and vehicle/world collision response.
  - Staged RHD vehicle enter/exit state machine (`TransExitOpenDoor`, `TransExitStepOut`, `TransExitCloseDoor`, `TransEnterOpenDoor`, `TransEnterStepIn`, `TransEnterCloseDoor`) gated at `|speedKmh| <= 5.0f` with right-side driver door preference and walkable fallback (`findSafeExitWorldPos`).
  - 11 animation states (`AnimIdle`..`AnimFallDown`) and over-the-shoulder camera (`camPosX/Y/Z`, `camYaw`, `camPitch`, `camFov`) with smooth enter/exit blending and obstacle pull-in.
  - Clean Part 2 interface hooks (`setAiming`, `triggerShoot`, `applyDamage`, `heal`, `setFallDown`).
  - JSON persistence (`toJson` / `fromJson`) hooked into `GameManager`.
- **`NpcSystem` (`src/NpcSystem.h`, `src/NpcSystem.cpp`):**
  - Data structures for 8 states (`Waiting`, `WalkingToCar`, `Boarding`, `Seated`, `Alighting`, `Following`, `DoingTask`, `Safe`), health, vehicle proximity pause (`isVehicleBlockingPath`), hazard flee hook (`fleeFromHazard`), and combat damage (`applyDamage` -> `npcDefeated`).
  - Strict 4-passenger cabin slot management (`allocateFreeSeat` reserving across `Seated`, `WalkingToCar`, `Boarding`, and `Alighting` seats `0..3`, keeping RHD front driver seat `+0.38, 0.36, +0.08` dedicated to Ramesh).
  - Real-time QML models (`worldNpcs`, `seatedPassengers`, `rosterHudList`) and JSON persistence.
- **`NpcTaskSystem` (`src/NpcTaskSystem.h`, `src/NpcTaskSystem.cpp`, `data/npc_tasks.json`):**
  - Data-driven task definitions resolved via `MissionSystem::resolveLocationCoords`.
  - Supports all 9 task types (`OpenGateOrShutter`, `PushBarricade`, `TreatInjured`, `HackPanel`, `CarryStretcher`, `RepairCar`, `ClearDebris`, `FireFlare`, `TalkToPerson`).
  - Cleanly disembarks `Seated` NPCs beside the vehicle door when assigned a field task, dynamically clears nav blockers on completion (`blocksNav`), and provides prioritized single `E` context prompts (`updateContextPrompt` / `handlePrimaryInteract`).

## 3. QML Visual & HUD Layer
- **[HumanoidModel.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/HumanoidModel.qml):** Articulated primitive rig with `seatedPose`, `hideHeadAndUpperTorso` (for first-person cockpit compatibility), color customization, and procedural limb swing/lean parameters.
- **[CarVisualModel.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/CarVisualModel.qml) & [CockpitVisualModel.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/CockpitVisualModel.qml):** Hollowed interior floor/seats/pillars, hinged front doors (`leftDoorDeg` / `rightDoorDeg`), tinted glass, and rear-passenger silhouettes visible in the cockpit rear-view mirror.
- **[OnFootNpcOverlay.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/OnFootNpcOverlay.qml):** On-foot vitals bar, `SURVIVORS & CABIN (X / 4 IN CAR)` roster with string state badges, prioritized `E:` prompt pill, task progress bar, and `F15` nav debug badge.
- **[Scene.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/Scene.qml):** Input routing (`"car"` vs `"on-foot"`), mouse hover/drag look, `F15` nav debug toggle, `cameraRig` blending, seated driver + 4-passenger cabin rendering, world NPC + task prop rendering, and `FrameAnimation` updates.
