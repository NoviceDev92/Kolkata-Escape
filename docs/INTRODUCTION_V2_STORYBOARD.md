# Introduction V2 Storyboard

**Runtime source:** `assets/story_intro/slides_v2.json`, delivered through the existing `StorySlidePlayer` and `IncidentPlayer` flow.

## Pre-fracture deck: `intro_v2_pre`

| Panel | Image / setting | Speaker and beat | Transition |
| --- | --- | --- | --- |
| 1 | `assets/story_intro/slide_01.jpg` — ordinary morning | Narrator establishes 8:12 AM and the everyday Jadavpur atmosphere. | Dip to black. |
| 2 | `assets/story_intro/slide_02.jpg` — Gate 3 | Ramesh introduces Mira, Rohan, and Sen's lab request. | Crossfade. |
| 3 | `assets/story_intro_v2/v2_03_sen_call1_curious.jpg` — lab call | Sen calmly describes a rhythmic, unusual harmonic. | Crossfade. |
| 4 | `assets/story_intro_v2/v2_04_ramesh_call1_calm.jpg` — university courtyard | Ramesh answers normally; the threat is not yet understood. | Crossfade. |
| 5 | `assets/story_intro/slide_05.jpg` — sky fracture | Mira notices the streetlamps failing and tells Ramesh to look up. | Flash/shake into reused live/baked IncidentPlayer sequence. |
| 6 | `assets/story_intro/slide_06.jpg` — first impact | Ramesh directs students back behind campus gates. | Crossfade to the incident aftermath. |

## Post-fracture deck: `intro_v2_post`

| Panel | Image / setting | Speaker and beat | Transition |
| --- | --- | --- | --- |
| 7 | `assets/story_intro/slide_03.jpg` — emergency call | Sen's second call is frightened and cuts off as he reports damage near Bijoygarh. | Dip to black. |
| 8 | `assets/story_intro_v2/v2_09_cell_outage_bijoygarh.jpg` — network status | Cellular service fails across the sector. | Flicker/crossfade. |
| 9 | `assets/story_intro_v2/v2_10_sen_stranded_bijoygarh.jpg` — Bijoygarh residential road | Sen shelters beside cracked residential gates, inside the city perimeter. | Crossfade. |
| 10 | `assets/story_intro/slide_07.jpg` — mission deployment | Ramesh commits to the Bijoygarh pickup and Prajukti Bhavan delivery. | Dip to M01. |

## Flow guarantees and limits

- New Game requests `intro_v2_pre`; after the existing fracture sequence, it requests `intro_v2_post`, then begins M01.
- Replay Intro requests the same decks without resetting campaign state and restores the previous game state after the post-fracture deck.
- Continue loads the saved slot directly and does not request either V2 deck.
- The story panels display text in QML rather than baking captions into the artwork.
- This is a code/data storyboard. New Game, Replay, skip, and Continue ordering still need an in-game verification run before release acceptance.
