# Part 1 Verification & Test Results

## 1. Story Mode Part 1 Suite (`KolkataEscape.exe --test-story-part1`)
Executed after final edit on `Desktop_Qt_6_12_0_MinGW_64_bit_Debug` — **Command exited with code `0` (`=== [StoryPart1Suite] ALL PASSED= true ===`)**.

| Check | Description | Observed Output | Status |
|---|---|---|---|
| **Test A** | Protected Intro (`StoryIntro`/`IntroSlides`), `Act0` exit lock, `>5 km/h` block, RHD car exit | `intro= true act0Lock= true spdBlock= true onFoot= true` | **PASS** |
| **Test B** | On-foot walk, sprint speed multiplier, jump delta, wall/car push | `walkM= 3.42017 sprintM= 6.39056 jumpPeakDelta= 0.888832` | **PASS** |
| **Test C** | Move to RHD door & re-enter car (`target == "car"`) | `ok= true` | **PASS** |
| **Test D** | NPC spawn, 4-seat cabin capacity (`4/4`), 5th rejection (`Babu-da`), alight & reboard | `seated4= 4 reject5th= true alighted= 4 reboard= 2` | **PASS** |
| **Test E** | Navigation pathfinding, elevated flyover deck (`layer 1`), `F15` overlay verts | `wpts= 4 flyY= 7 flyWalk= true dbgVerts= 4436` | **PASS** |
| **Test F** | Timed & multi-NPC tasks (`TreatInjured`, `HackPanel`, `RepairCar`, `CarryStretcher`) | `mira= true rohan= true gopalRep= true vehHp= 100 stretcher= true` | **PASS** |
| **Test G/H** | Save/load roundtrip preserving on-foot state & completed tasks | `completed= 4 restoredOnFoot= true` | **PASS** |
| **Test I** | CPU step cost across `PlayerCharacter`, `NpcSystem`, `NpcTaskSystem`, `NavigationSystem` debug refresh (240 ticks) | `avgCombinedTickMs= 1.429 ms` (budget `< 4.0 ms`) | **PASS** |
| **Visual & QML** | Rendered verification frame & QML runtime log inspection | `story_part1_verification.png (1600x1000)` saved; zero QML `OnFootNpcOverlay` / `Scene.qml` property errors | **PASS** |

## 2. QML Static Validation (`qmllint`)
- Ran `qmllint --unqualified disable` on `OnFootNpcOverlay.qml`, `HumanoidModel.qml`, `CarVisualModel.qml`, `CockpitVisualModel.qml`, and `Scene.qml`: **exit code `0`**, zero errors/warnings.

## 3. Startup Vehicle / Cockpit / Flyover Self-Tests (Executed at Launch)
- `CAMERA TEST RESULT: PASSED (VERIFIED)`
- `STAGE 4A PART 2 COCKPIT TEST RESULT: ALL 6 TESTS PASSED (VERIFIED)`
- `FLYOVER TEST RESULT: chains= 47 | ramps(40/80/140)= CHECK | underpass(y=0)= PASS | gapSlowFall= PASS | gapFastJump= PASS`

## 4. Race Mode V2 Regression Check (`KolkataEscape.exe --test-race-v2`)
- `V2-T2 PhysicsCal`: `ok= true` (`t60= 4.46667 s | t100= 9.01667 s | top= 170.232 km/h | nitroTop= 220.676 km/h`)
- `V2-T3 FpsInvariance`: `ok= true` (`spread= 0.210327`)
- `V2-T4 Surfaces`: `ok= true` (`asphGrip= 1 grassGrip= 0.55 waterGrip= 0.35`)
- `V2-T5 Econ&Nav`: `ok= true` (`coins= 224 buy= true emp= true cdBlk= true ctr= true finZero= true`)
- `V2-T6 Render`: `race_v2_splitscreen.png (1600x1000)` saved cleanly
- Note: `V2-T1 BakedMap` reported `ALL PASSED= false` (`exit code 1`) solely because pre-existing `data/race/kolkata_race_v2.bin` (`0014634`) intentionally omits internal walls (`walls= 0`), unrelated to Story Part 1.
