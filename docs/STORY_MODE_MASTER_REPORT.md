# Story Mode Master Report

**Updated:** 30 November 2026. This report describes the compact professor-demo campaign and the latest implementation pass. The project build is being checked; a live end-to-end playthrough has not been performed.

## Current campaign

| Mission | Player experience | Story purpose |
| --- | --- | --- |
| M01 - Rescue Professor Sen | Short Bijoygarh to JU rescue route | Introduces Sen and the sky fracture. |
| M02 - The Last Local | Station approach, passenger rescue, recording recovery, and return to Gate 3 | Establishes Kael-Vor, the human stakes, and the evidence. First on-foot set piece. |
| M03 - The Jadavpur Relief Run | Local KPC convoy route followed by the school radio link | Connects the hospital, school, and shelter. |
| M08 - The Unanswered Signal | Return to Prajukti Bhavan and compare the recording | Explains the three Anchors and an unidentified answering pulse. |
| M16 - The Signal Beyond the Veil | Student teams hold a calibrated transmitter at the JU lab | Disables the first two Anchors and receives one unknown reply. NPC teams visibly work. |
| M17 - The Last Anchor | South City Harvester operation, with two get-out-and-interact objectives | Ramesh and the student team end the Veil. This is the second on-foot set piece. |
| M18 - Last Road Out | Short drive from South City to Jadavpur 8B, followed by the preserved Kael-Vor/Vajra fight | Shows the homeworld breaking, the Armada losing command, and survivors reaching dawn. |

Only seven mission records remain active. M03-M18 stay within Jadavpur, KPC, Bijoygarh, and the South City edge. The old far-south, bypass, and Garia errands are removed from the playable chain.

## Implementation status

- M03, M08, M16, M17, and M18 each present two illustrated story panels. Captions state the problem, the player's action, and the next reason to act.
- The M02 station rescue and M17 Harvester relay are the two planned on-foot set pieces. M17 requires the player to stop and leave the car before interacting with the shield relay and Anchor.
- Student teams at the M16 transmitter and M17 Harvester now have visible work animations rather than standing idle.
- The 32-second final NPC sequence retains its Kael-Vor/Vajra confrontation and homeworld-destruction outcome. The homeworld-break beat holds for two seconds, followed by a three-second Kael-Vor fall and fleet-withdrawal resolution. It uses a generated local evacuation-arena background plate; the characters continue to use procedural humanoid models rather than custom skeletal rigs.
- On-foot camera look applies mouse sensitivity once, moves right when the mouse moves right, and keeps WASD movement aligned with camera heading. The over-the-shoulder camera follows behind with obstacle pull-in.
- Checkpoint/autosave behavior is preserved. Old saves for removed M04-M07 missions resume at M03; M09-M15 resume at M08. Old far-away M18 route saves are relocated to the South City start.

## Verification limits

- Mission, target, dialogue, event, image, and deck references were checked structurally. Active route locations resolve to the authored Jadavpur-area map.
- The Qt 6.12 MinGW Debug target compiled successfully. A short 16-second startup smoke run logged 7 missions and 15 active story beats; the undefined replay-menu boolean warning was fixed and did not recur in that run. The finale background asset is present and referenced by the scene. No full game playthrough or screenshot-based visual acceptance pass has been performed, so finale framing, NPC pose readability, mouse sensitivity, and mission interaction flow still need hands-on review.
- A fresh CMake build after the menu-QML fix completed successfully. Qt runtime DLLs and QML modules were deployed to the ignored local build output for the smoke run; automatic Qt deployment on a clean build was not added.
