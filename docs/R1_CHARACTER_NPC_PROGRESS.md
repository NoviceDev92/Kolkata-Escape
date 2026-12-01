# Part 1 Progress — On-Foot Character, NPC System & Navigation

## Completed Milestones
1. **Navigation Grid & Pathfinding (`NavigationSystem`):**
   - Implemented sparse `32m x 32m` LRU chunked 1 m navigation grid supporting Layer 0 (ground) and Layer 1 (elevated flyover decks & ramp transitions).
   - Added A* pathfinding, circle collision resolution (`resolveCirclePush`), dynamic obstacle control, and `F15` wireframe/ribbon overlay (`debugGeometry`).
2. **Third-Person On-Foot Character (`PlayerCharacter` & `HumanoidModel.qml`):**
   - Implemented Ramesh's third-person locomotion (`WASD`, `Shift` sprint, `Space` jump), collision handling, 11 animation states, smooth OTS camera, and `< 5 km/h` RHD driver-door enter/exit transitions.
3. **NPC Squad & Cabin Occupancy (`NpcSystem`):**
   - Implemented 8-state NPC lifecycle, `WalkingToCar`/`Boarding`/`Seated`/`Alighting` door animations, strict 4-seat cabin enforcement (`allocateFreeSeat` reserving pending boarders cleanly), vehicle avoidance, and Part 2 damage/flee interfaces.
4. **Interactive NPC Tasks & Prompts (`NpcTaskSystem` & `data/npc_tasks.json`):**
   - Implemented all 9 data-driven task types (`TreatInjured`, `HackPanel`, `RepairCar`, `CarryStretcher`, `OpenGateOrShutter`, `PushBarricade`, `ClearDebris`, `FireFlare`, `TalkToPerson`), automatic car exit for seated assignees, and contextual `E` prompt prioritization.
5. **Vehicle Interior, Scene & Persistence Integration:**
   - Opened [CarVisualModel.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/CarVisualModel.qml) cabin + added hinged front doors and seated passenger silhouettes in [CockpitVisualModel.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/CockpitVisualModel.qml).
   - Added [OnFootNpcOverlay.qml](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/qml/OnFootNpcOverlay.qml) HUD, [GameManager.cpp](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/src/GameManager.cpp) slot save/load serialization (`characterState`, `npcState`, `taskState`), and `--test-story-part1` verification suite in [main.cpp](file:///c:/Users/user/OneDrive/Desktop/Projects/Kolkata_Escape/3D%20version/src/main.cpp).
6. **Bug Fixes Verified During Restoration & QA:**
   - Fixed `font.pixelSize: 9.5 -> 9` integer type assignment and `RowLayout` sizing warnings in `OnFootNpcOverlay.qml` (`qmllint` clean exit 0).
   - Added missing `"scale"` property to `NpcSystem::syncModelsAndMission()` eliminating `Scene.qml:2907` QML warnings.
   - Fixed `OnFootNpcOverlay.qml` state display (`modelData.stateName`) and bottom margin stacking above the bottom-left key hint bar.
   - Fixed seat overbooking (`allocateFreeSeat` now reserves `WalkingToCar` seats) so a 5th NPC is properly rejected at `4/4` capacity.
