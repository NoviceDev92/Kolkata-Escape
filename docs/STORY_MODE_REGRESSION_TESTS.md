# Story Mode Regression Matrix

**Policy for this handoff:** The user asked for implementation and specifically said they would handle extensive bug-fixing/testing. The basic configured Debug build and lightweight data checks are being run; no full playthrough or rigorous regression suite is claimed.

| Check | Expected result | Current evidence | Status |
| --- | --- | --- | --- |
| Mission and dialogue JSON parse | Both edited files parse as JSON. | PowerShell JSON parse succeeded. | Verified structurally. |
| Mission target IDs | M01–M18 route and step targets exist in `data/mission_map.json`. | 18 missions checked; 0 missing location IDs. | Verified structurally. |
| Dialogue references | Linked, start, and completion dialogue IDs exist. | 0 missing dialogue references across M01–M18. | Verified structurally. |
| Objective-step persistence | Checkpoint and save slot store current step; loading restores it. | `MissionSystem::restoreCurrentStep`, checkpoint `stepId`, save `missionStepId`. | Code implemented; runtime unverified. |
| Checkpoint story context | Retry restores stage flags and checkpoint-time damage, character, NPC, and task state. | Checkpoint JSON `context` and `GameManager::restoreCheckpointContext`. | Code implemented; runtime unverified. |
| Periodic autosave | Active Story Mode writes a durable slot every 60 seconds and after mission/objective progression. | `GameManager::tick`, mission and step signal handlers; atomic `QSaveFile`. | Code implemented; runtime unverified. |
| Difficulty rule | Hard retains mission-start retry point while the Continue slot autosaves. | `CheckpointSystem::recordMidMission` rejects Hard; caller still saves the slot. | Code path verified; runtime unverified. |
| Introduction V2 / Continue / Replay | New Game and Replay use V2, Continue resumes without replaying it. | Existing `GameManager` and `main.cpp` connections, documented in `INTRODUCTION_V2_STORYBOARD.md`. | Code implemented; runtime unverified. |
| M04/M08/M16 comic deck selection | The relevant mission-start deck loads from `assets/story_campaign/campaign_slides.json`. | Manager emits deck IDs; main routes them to campaign deck; assets exist. | Code/data wired; runtime image-load unverified. |
| Finale NPC fight | Vajra arrives only in the finale and fights Kael-Vor as an NPC. | Storyboard authored; no implementation exists yet. | Not implemented; intentionally last. |
| Full campaign completion | M01 through epilogue, including every mission transition and failure/retry. | No end-to-end runtime session in this handoff. | Not tested. |

## Build record

The first configured Debug build completed. An incremental build is now compiling source changes made after that first build started; final link status will be added after completion. The project uses the existing Qt 6.12 / MinGW build directory. No performance claim or manual runtime pass is recorded.
