# Antigravity Takeover Audit

**Audited:** 30 November 2026  
**Repository:** `KolkataEscape` on `main` tracking `origin/main`  
**Scope:** Current working tree, including uncommitted Antigravity handoff work.

## Executive status

The project has a working C++17 / Qt 6 / Qt Quick 3D foundation with mission, vehicle, navigation, NPC, railway, VFX, dialogue, cutscene and save systems. The current handoff contains a substantial but incomplete Story Mode pass: M01 and M02 gameplay state has been added, alongside new comic art and an extended slide renderer. The principal defect is integration: the new story assets and deck support are not connected to the runtime flow.

No destructive repository action was performed during this audit.

## Repository and build structure

| Area | Actual implementation |
| --- | --- |
| Entry points | `src/main.cpp` creates the Qt application and wires systems; `qml/Scene.qml` is the 3D world; `qml/MenuScreens.qml` renders menu, story-slide and briefing UI. |
| Build | `CMakeLists.txt`; C++17; Qt Quick, Quick3D, Widgets and Multimedia; optional local Race Mode target and `RaceMapBake` utility. |
| World data | `data/kolkata.json` with data-driven mission, dialogue, cutscene, event, task and road-obstacle JSON. |
| Story systems | `GameManager`, `MissionSystem`, `DialogueSystem`, `CutsceneSystem`, `IncidentPlayer`, `StorySlidePlayer`, `NpcSystem` and `NpcTaskSystem`. |
| Art and audio | Story panels in `assets/story_intro/`, `assets/story_intro_v2/`, `assets/story_m02/`; generated audio in `assets/audio/`. |
| Save/runtime output | `saves/`, `cache/` and `build/` are ignored generated directories. |

The configured local build is Qt 6.12.0 with MinGW 13.1 in Debug mode. Existing built executables are present. Build and regression verification are tracked separately in the implementation work.

## Antigravity handoff inventory

The working tree has 27 modified tracked files and the following untracked deliverables:

- `assets/story_intro/slides_v2.json` and four V2 panels.
- `assets/story_m02/` with twelve illustrations and a 13-panel deck across four sequences.
- M02 progress and test documents.
- Three visual verification captures and a Race Mode capture.

The tracked edits cover M01/M02 mission data, dialogue, event beats, obstacle data, UI, `GameManager`, navigation, NPC tasks, railway state, VFX and StorySlidePlayer.

## Requirement status

| Feature | Status | Evidence and decision |
| --- | --- | --- |
| Existing map and OSM road graph | Complete / retained | `data/kolkata.json`, `MapData`, `NavigationSystem` and route data are established. No replacement map is required. |
| Legacy story slides | Complete as reference | Seven legacy panels remain in `assets/story_intro/slides.json`; preserve as source material only. |
| Introduction V2 artwork and storyboard data | Unintegrated | V2 assets exist and all referenced image paths resolve, but `main.cpp` loads only legacy `slides.json`. |
| New Game Introduction V2 flow | Broken | `GameManager::startNewGame()` starts Phase A gameplay and dialogue directly; it never requests the curated V2 sequence. |
| Replay Intro | Broken | Replay uses the legacy deck, not V2. It must be redirected without mutating campaign state. |
| Shared deck-capable StorySlide renderer | Partial | `StorySlidePlayer::loadDeck()` and the QML overlays are implemented, but no runtime call uses the new deck API. |
| M01 mission definition | Partial / inconsistent | Mission data correctly names Bijoygarh, but `GameManager` still contains Ranikuthi text and stale hard-coded Professor Sen spawn coordinates. |
| M01 winch / obstacle flow | Partial | Data, obstacle system and mission wiring exist. Route and runtime behavior must be verified after the location correction. |
| Repair Gear | Missing | Existing vehicle repair restores to full health; no 5% collectible, pickup state, HUD response or scarcity data exists. |
| M02 gameplay | Partial | Mission stages, station NPC tasks, seat cap, recording interaction, hologram and shelter state are present in code/data. |
| M02 comic narrative | Unintegrated | All M02 deck image paths resolve, but no runtime reference loads `m02_slides.json`; M02 currently advances through dialogue and gameplay without the comic sequences. |
| M02 persistence | Partial | State fields and save/load code exist; must be verified with an independent rebuilt binary. |
| M03 and later campaign | Missing as playable content | Legacy campaign-map documentation outlines locations through M18, but no approved integrated mission implementation, story flow or finale exists. |
| Final campaign, Anchors, Vajra and epilogue | Missing | These must be authored and implemented after the opening through M02 foundation is verified. |

## Reusable work

- The Qt/CMake architecture, real-world map, routing, vehicle, NPC, railway, VFX and audio systems.
- The existing `IncidentPlayer` sky-fracture sequence.
- Legacy story art as visual reference, plus the new V2/M02 illustrations and structured deck data.
- The M02 station interactions, passenger capacity constraints, Kael-Vor hologram, save fields and supporting UI.
- Data-driven mission, dialogue, cutscene, event and task formats.

## Corrections required before campaign expansion

1. Establish one story-sequence coordinator around the existing `StorySlidePlayer`, `IncidentPlayer` and `GameManager`; do not create a second story renderer.
2. Make V2 the canonical New Game and Replay Intro sequence, retaining legacy slides as reference only.
3. Remove stale Ranikuthi references and derive Professor Sen's spawn position from the `professor_sen_home` mission location instead of copied coordinates.
4. Add the data-driven Repair Gear pickup mechanic to the existing vehicle-health system.
5. Connect each M02 deck to its corresponding mission transition, then verify skip, retry, save/load and replay behavior.
6. Stabilize and test M01/M02 before adding remaining campaign missions and final-cinematic systems.

## Risks

- The current working tree is intentionally dirty and belongs to the project owner; do not reset, checkout or overwrite it.
- Existing progress documents state tests passed, but those results must be independently reproduced after integrating the unconnected story work.
- The stated M03–M18 map pacing is a useful location reference, not proof of an implemented campaign or approved detailed story.
- Text encoding in several existing documents is inconsistent; new files should be written as UTF-8.

## Takeover conclusion

Antigravity produced useful gameplay and visual foundations, but the story experience cannot be considered complete because the new canonical opening and M02 comic sequences are unused at runtime. The next implementation phase therefore focuses on integrating and testing those foundations before extending the campaign.

## Recovery implementation update

The following recovery work has now been applied without discarding any
Antigravity handoff files:

- `GameManager`, `main.cpp` and the existing `StorySlidePlayer` now make the
  V2 opening authoritative for both New Game and Replay Intro. Replay restores
  the exact pre-replay state and does not create a new campaign or alter saves.
- The existing incident renderer remains the single sky-fracture sequence. The
  post-incident V2 deck hands off into M01 only for a new game.
- M02's four existing comic decks are routed through that same slide renderer:
  lab opening, station arrival, Kael-Vor broadcast and shelter ending. No
  duplicate cinematic engine was introduced.
- M01 now derives Professor Sen's spawn from the active Bijoygarh mission
  target, replacing the stale hard-coded Ranikuthi location.
- `data/missions.json` now contains a linked M01-to-M18 campaign using the
  verified location IDs, existing road graph, blocked-edge definitions and
  M03-to-M18 event beats from `mission_map.json` / `event_beats.json`.
- The custom M02 completion screen now releases into the standard mission
  sequence and starts M03, instead of leaving the campaign stranded at the
  shelter overlay.

### Current validation note

JSON validation confirms 18 mission definitions, valid location targets,
valid next-mission links and valid M03-to-M18 event-beat references. A debug
build compiled all changed C++ and generated QML sources through the final
executable link invocation. The local MinGW linker produced no diagnostic but
did not finish within the bounded check, so a completed executable link and
runtime playthrough remain unverified rather than being reported as passed.


## Campaign completion update — 30 November 2026

The existing single StorySlidePlayer now routes illustrated briefings for every mission from M03 through M17. Twelve new panels were generated in the established comic style and added under assets/story_campaign/; M04, M08, and M16 retain their existing panels. Mission/deck/image reference validation reports 18 missions, 20 map locations, 15 campaign decks, and no broken references.

Student rescue and relay crews are now instantiated at the M04–M07, M10–M16 field operations and secured through existing NPC states. Deduplicated rescued totals persist with NPC save data and appear in the ending UI. Checkpoints retain the current objective and scene context, with atomic Continue saves at objective transitions and a 60-second Story Mode autosave.

These additions have not been verified through a manual campaign run. The final configured Qt 6.12 / MinGW Debug build completed successfully. The finale scene uses timed NPC poses on the existing procedural humanoid rig; no manual runtime review has been performed.
