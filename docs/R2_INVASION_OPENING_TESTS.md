# R2 — Story Opening & M01 Verification Tests

## Automated Verification Commands Executed
1. **Part 2 End-to-End Suite:** `KolkataEscape.exe --test-story-part2` -> **Exit Code 0 (`ALL PASSED= true`)**
2. **Part 1 Regression Suite:** `KolkataEscape.exe --test-story-part1` -> **Exit Code 0 (`ALL PASSED= true`)**
3. **QML Static Analysis:** `qmllint.exe qml\Scene.qml qml\OnFootNpcOverlay.qml qml\MenuScreens.qml` -> **Exit Code 0 (zero syntax/property/type errors)**

## Part 2 Test Matrix Results (`--test-story-part2`)

| Test | Verification Focus | Measured Result | Status |
|---|---|---|---|
| **Test A** | 08:12 AM Morning & 1st Call | `stage=1` (`StagePeacefulMorningCall1`), badge `"08:12 AM — ATTACK DAY"`, `veh=43`, `ped=59`, `activeSiteCount=0`, `invasionDirector.active()=false`, `dlg="DLG_PHASE_A_CALL1"` | **PASS** |
| **Test B** | Reused Sky Fracture | `stage=2` (`StageSkyFracture`), `state=2` (`StoryIntro`), `incMode=1`, `incDur=26s` (`IncidentPlayer`) | **PASS** |
| **Test C** | 2nd Call & Cell Outage | `call2=true` (`DLG_PHASE_C_CALL2` Ranikuthi), `cellDown=true`, `phoneCallsDisabled=true`, transitions into `"M01_RESCUE_SEN"` | **PASS** |
| **Test D** | Pedestrian Evacuation | `initPeds=59 -> nowPeds=0`, `sheltered=59` during `CityUnderAttack` | **PASS** |
| **Test E** | Traffic Pull-Over & Stop | `movingVeh=0`, `stoppedEmerg=30` | **PASS** |
| **Test F** | Road Obstacles & Collision | `active=5`, `edges=15`, `routedM=3688.6`, car stopped short of Bijoygarh fallen tree (`distFromTree=8.78m`) | **PASS** |
| **Test G** | In-Car Winch Clearing | `ready=true`, `winch=true`, `stillInCar=true`, `cleared=1`, `edgesNow=13` | **PASS** |
| **Test H** | Timer Scaling & Checkpoint Retry | Easy `450s`, Normal `300s`, Hard `240s`; timer expiry triggers `GameOver`; `restartFromCheckpoint` restores `Playing` + full timer & obstacles | **PASS** |
| **Test I** | Ranikuthi Contact & Boarding | `s2=true` (`M01_S2`), `prompt=true` (`E: CONTACT PROFESSOR SEN`), `boarded=3` (`Seated`), `pax=1`, advances to `"M01_S3"` | **PASS** |
| **Test J** | Prajukti Lab Arrival & Scope Stop | `arrived=true` (`StageM01LabArrival`, `DLG_M01_LAB_ARRIVAL`), `complete=true` (`StageM01Complete`), `missions=1` | **PASS** |
| **Test K** | Explore Preservation & CPU Budget | `exploreClean=true`, `avgTickMs=0.693 ms` (< 4.0 ms 60 FPS CPU tick budget) | **PASS** |

## Part 1 Regression Results (`--test-story-part1`)
- `Test A (Intro & Car Exit)`: PASS
- `Test B (Locomotion)`: PASS
- `Test C (Car Re-Entry)`: PASS
- `Test D (NPC Seats & Board)`: PASS (`4/4` seats enforced, 5th rejected)
- `Test E (NavGrid & Flyover)`: PASS
- `Test F (NPC Tasks)`: PASS (`mira`, `rohan`, `gopalRep`, `stretcher`)
- `Test G/H (Save/Load)`: PASS
- `Test I (CPU Perf)`: `avgCombinedTickMs = 1.899 ms` -> **PASS**

## Visual Capture Verification
- Inspected `story_part2_verification.png` (`1600x1000`): confirmed Bijoygarh Main Road Fallen Banyan Tree model, front-bumper amber steel tow cable extending directly to the trunk, `HOLD E: CLEAR FALLEN BANYAN TREE (2.6s)` progress bar, `08:15 AM — ATTACK DAY / CELLULAR NETWORK UNAVAILABLE` top-right badge, and Radio dialogue box with zero HUD overlap.
