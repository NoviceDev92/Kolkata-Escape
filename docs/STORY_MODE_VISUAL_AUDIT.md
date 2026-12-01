# Story Mode Visual Audit

**Scope:** Repository-level asset and reference audit. The images listed below were inspected or generated as indicated; runtime loading and in-game layout have not been visually verified in this turn.

## Existing story art retained

| Group | Files | Role | Integration status |
| --- | --- | --- | --- |
| Legacy intro | `assets/story_intro/slides.json` and original panels | Historical reference deck | Kept intact. |
| Introduction V2 | `assets/story_intro/slides_v2.json`, `assets/story_intro_v2/` | Canonical opening and post-incident sequence | Connected by existing StorySlidePlayer flow; generated panels remain unmodified. |
| M02 | `assets/story_m02/m02_slides.json`, twelve M02 panels | Lab, station, broadcast, and shelter sequences | Connected through the shared renderer. |
| Campaign M04 | `assets/story_campaign/m04_southern_relief.png` | Student relief convoy at the hospital | New image generated in the project's painted comic style and added to `m04_southern_relief` deck. |
| Campaign M08 | `assets/story_campaign/m08_unanswered_signal.png` | Sen, Ramesh, and Mira identify the unexplained waveform | New image and `m08_unanswered_signal` deck; reveal remains unidentified. |
| Campaign M16 | `assets/story_campaign/m16_student_transmitter.png` | Students assemble Sen's transmitter | New image and `m16_student_transmitter` deck; no recipient is depicted. |
| M18 ending | `assets/story_final/m18_final_escape_v1.png` | Current final escape card | Connected to existing M18 ending flow. |

## Style observations

The inspected M02 reference panel uses expressive Indian characters, crisp dark contours, painterly shading, cyan instrument light, navy shadows, and warm localized highlights. The new campaign panels follow that look and leave dialogue outside the image so the existing QML renderer owns text and timing. Characters should be checked against the full established reference set before producing more panels.

## Remaining coverage

M03, M05–M07, M09–M15, and M17 need bespoke illustrations and storyboard entries. Finale-specific Vajra art is reserved until the finale sequence is implemented. Do not use internal filenames, debug text, or incidental assets to expose Vajra before that sequence.
