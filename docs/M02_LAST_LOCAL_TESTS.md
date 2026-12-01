# Part 3 — M02: The Last Local — Test & Verification Report

## Automated Suites Run (Post Final Edit)

### 1. `--test-story-part3` (`StoryPart3Suite`, Exit Code `0`)
| Case | Description | Verified Assertions | Result |
|------|-------------|---------------------|--------|
| **Test 3A** | M01 -> M02 Lab Discovery & Route | `labDisc=true`, `phaseA=true`, `routedDistM=2075.09`, no opening/sky-fracture replay, `cellNetworkUnavailable=true` | **PASS** |
| **Test 3B** | Phase A Approach Winch & Station Arrival | `near=true`, `cleared=true` (edges `131`, `158` cleared), `arrived=true`, `tracksBlocked=true`, `st_injured` & `st_pax_1..3` spawned | **PASS** |
| **Test 3C** | Phase B Station Disaster Rescue | `gateOpen=true`, `treatMidProg=true` (Mira 6.0 s active care), `treatDone=true` (`st_injured` healthy & boardable), `evacDone=true`, `stage=10` | **PASS** |
| **Test 3D** | Phase C Hold-E Signal Download | `near=true`, `earlyCancel=true` (releasing at 2.5 s does not recover), `downloaded=true` after 8.0 s hold, non-repeatable guard active | **PASS** |
| **Test 3E** | Kael-Vor Broadcast Cutscene & Hologram | `holo=true`, `CS_KAELVOR_BROADCAST` (12.6 s), `DLG_KAELVOR_BROADCAST`, screenshot `story_part3_kaelvor_hologram.png` (`1600x1000`), `escapeStarted=true` | **PASS** |
| **Test 3F** | 4-Seat Limit, Overflow Hold & Escape Fleet | `pax=4` (strict max 4: `mira`, `st_injured`, `st_pax_1`, `st_pax_2`), `asmSafe=1` (`st_pax_3` `Safe`), `ships=4`, `escapeRouteM=775.696` | **PASS** |
| **Test 3G** | Shelter Reunion, M03 Unlock & Save/Load | `shelter=true`, Gate 3 locked (`isLocked() == true`), `m02Done=true` (`safeAssemblyCount == 4`, `mira` & `prof_sen` `Safe`, M03 available & not auto-started), `reloaded=true`, `exploreIsolated=true` | **PASS** |

### 2. Regression & Tooling Checks (Post Final Edit)
- **`--test-story-part2` (`StoryPart2Suite`)**: **PASS** (`ALL PASSED= true`, exit code `0`) — same-morning 08:12 AM opening, reused `IncidentPlayer` sky fracture, cell outage, city evacuation, Bijoygarh winch clear, M01 Sen rescue, Lab readout, ExploreMap perf.
- **`--test-story-part1` (`StoryPart1Suite`)**: **PASS** (`ALL PASSED= true`, exit code `0`) — CPU tick perf `avgCombinedTickMs=1.635 ms` (< 4.0 ms budget), on-foot/vehicle transition, NPC seating & co-op/medical tasks, save/load roundtrip.
- **`qmllint.exe`**: **PASS** (exit code `0`) on `qml/Scene.qml`, `qml/OnFootNpcOverlay.qml`, and `qml/MenuScreens.qml`.
- **Visual Inspection**: Inspected `story_part3_kaelvor_hologram.png` (`1600x1000`), confirming the ~60 m Kael-Vor bust & rings centered over Jadavpur Railway Station canopies above the Sealdah-Namkhana tracks and zero overlap between `attackDayTimeBadge` (`08:36 AM — JADAVPUR STATION`) and the `JADAVPUR RAILWAY STATION` schedule panel.
