# Last Road Out: Kolkata Escape - Compact Campaign Story Bible

**Status:** Seven-mission campaign arc for the professor presentation. It preserves the existing M18 final encounter and epilogue, cuts long-distance errands, and keeps only two planned on-foot set pieces. Live playthrough review remains outstanding.

## Core premise

At 8:12 AM, an alien invasion fractures the sky above South Kolkata. Jadavpur University student Ramesh, medical student Mira, Professor Sen, and a growing network of students try to keep people alive while learning why the city is sealed inside the Veil. The campaign remains a survival adventure rooted in local knowledge, engineering, communication, rescue work, and solidarity. Ramesh does not gain unexplained powers and the human cast does not defeat the Armada through conventional combat.

## Canon rules

- Professor Sen's data establishes that three synchronized Anchors sustain the Veil. He learns this through comparison of the lab measurements, the railway recorder, and later relay readings, rather than through one opening exposition dump.
- The three Anchors are staged locally: one beside the South City school shelter, one at the Jadavpur 8B relay, and the last beneath the South City Harvester. Student relay teams disable the first two remotely using Sen's measured resonance. The Harvester protects the third and requires a coordinated on-foot operation.
- The unexplained return signal is not fleet code. Its sender remains unidentified through the early and middle campaign. Do not name, show, or describe Vajra before the finale sequence begins.
- Vajra is an extraterrestrial being, not a prototype, weapon, or upgrade. Sen and the students build a transmitter; they do not build Vajra.
- The transmitter sequence is a risky human achievement: improvised power, student radio timing, engineering work, and Sen's calibration make one narrow transmission possible. The first response is brief and does not identify its source.
- Kael-Vor is the invading commander. His M02 broadcast establishes his presence; the final encounter is an authored cinematic event. The player does not defeat him directly.
- No gore, human enemy combat, or civilian harm is part of the campaign's tone.

## Character progression

| Character | Campaign contribution | Arc |
| --- | --- | --- |
| Ramesh | Drives rescue and relay routes, makes local decisions, and carries equipment where roads fail. | Moves from reacting to the emergency to trusting a coordinated student plan. His courage remains practical and human. |
| Mira | Medical triage, student coordination, radio timing, and protection of evacuees. | Becomes a field leader who balances urgency with care for people left behind. |
| Professor Sen | Interprets the initial readings, maps the Anchors, develops counter-frequency methods, and calibrates the transmitter. | Moves from isolated researcher to a scientific mentor who shares uncertainty and risk with the students. |
| Jadavpur students | Run convoys, staff school and hospital shelters, map routes, repair radio relays, and coordinate the final transmission. | Become an organized resistance through skills and cooperation rather than superpowers. |
| Kael-Vor | Broadcasts the Armada's ultimatum and directs pressure against resistance operations. | His control depends on the Anchor network; he escalates as the students expose and disable it. |
| Vajra | Unknown sender of the non-fleet reply until the finale. | Arrives only after the students' signal and joins the final confrontation as an independent NPC presence. |

## Compact campaign chronology

The playable campaign has seven missions total. Each mission answers three questions in its briefing: what changed, what Ramesh must do, and why the next step matters. The playable routes stay in Jadavpur, KPC, Bijoygarh, and the South City edge. No mission sends the player to the bypass or deep south.

| Mission | Story and play | Purpose |
| --- | --- | --- |
| M01 - Rescue Professor Sen | Reach Sen's home in Bijoygarh and take him to Prajukti Bhavan. | Introduce Ramesh, Mira, Sen, and the sky-fracture mystery. |
| M02 - The Last Local | Rescue the stranded Jadavpur Station passengers, recover the isolated recorder, see Kael-Vor's broadcast, and return to the Gate 3 shelter. This is the first deliberate on-foot set piece. | Establish the human cost, the alien commander, and the evidence the team needs. |
| M03 - The Jadavpur Relief Run | Lead the nearby medical convoy to KPC, then carry the school radio link to the South City shelter. One short local run builds the relief network. | Give the player a concrete reason to help, and connect the places used by later missions. |
| M08 - The Unanswered Signal | Bring the clean recording to Sen. The comparison reveals three synchronized Anchors and a second, unidentified signal. | Explain what the Veil is, what is holding it in place, and what remains unknown. |
| M16 - The Signal Beyond the Veil | The student engineering, computing, and medical teams assemble Sen's transmitter. Their counter-frequency disables the first two Anchors remotely and opens a temporary breach. One unknown reply arrives. | Make the human plan and its stakes explicit; preserve Vajra's identity for the finale. |
| M17 - The Last Anchor | At South City, get out of the car and work with the student crew to expose the Harvester relay and collapse the last Anchor. This is the second on-foot set piece. | Let the player perform the decisive human action that ends the Veil. |
| M18 - Last Road Out | Drive the short route to the Jadavpur 8B evacuation breach. The preserved final encounter follows: Kael-Vor and Vajra fight as NPCs, Kael-Vor's homeworld breaks apart, and the Armada loses its command link. | Deliver the planned climax and a clear resolution, then show the dawn epilogue. |

## Story logic and climax

Sen does not understand the Veil from one exposition dump. The station recorder, school relay, and lab readings give him enough evidence to identify three synchronized Anchors. The first two are disabled through the student transmitter; the Harvester protects the third and forces Ramesh into the South City on-foot operation.

The station's unknown reply remains unidentified until the final confrontation. The team's transmitter does not create Vajra. At the 8B breach, Kael-Vor blocks the evacuation. Vajra arrives in answer to the signal and fights Kael-Vor directly. The player's role remains practical: keep the escape route open while the two NPCs fight. The visual ending shows Kael-Vor's homeworld breaking apart, the Armada losing command, and the survivors escaping into the dawn.

## Player camera and movement

On foot, the third-person shoulder camera orbits with mouse or trackpad movement. W/A/S/D movement is relative to the camera's heading, so forward movement takes Ramesh toward the view. The camera follows behind with smoothing and obstacle pull-in. Mouse direction is corrected so moving right looks right; sensitivity is applied once rather than scaled twice.

## Runtime integration and current limits

- `MissionSystem` loads the compact campaign from `data/missions.json`; M18 retains its ID so the existing finale trigger, save state, skip path, and epilogue remain connected.
- M03-M18 targets use the local Jadavpur/KPC/Bijoygarh/South City map. Event beats for the compact route are also localized.
- The only designed get-out-and-interact chapters are the M02 station rescue and M17 Harvester relay operation. M16 has a brief transmitter interaction; routine NPC errands have been removed from the active path.
- M03, M08, M16, M17, and M18 use two story panels each, with captions that state context, action, and outcome.
- The finale uses a 32-second choreographed NPC timeline, the generated Jadavpur arena backdrop, skip-safe resolution, and the persisted dawn epilogue. The full-opacity homeworld break now holds for two seconds, followed by a three-second beat with Kael-Vor in the existing fall pose and Vajra standing. The alien characters use procedural humanoid models rather than bespoke skeletal rigs. The backdrop and Qt runtime were deployed into the ignored local build output; a clean build has not been checked for standalone Qt deployment.
- Saves/checkpoints remain enabled. Legacy checkpoints that refer to removed mission IDs migrate to the nearest active investigation or relief mission.
- The Qt 6.12 MinGW Debug target compiled successfully after the campaign, camera, and menu-QML changes. A short 16-second startup smoke run from the local Qt-deployed build logged 7 missions and 15 active story beats. The undefined replay-menu boolean warning seen before the QML fix no longer appeared. No full campaign playthrough or screenshot-based visual acceptance pass has been performed; camera feel, mission interactions, and finale framing remain unverified.
