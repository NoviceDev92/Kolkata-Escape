# Story Visual Style Guide

## Reference direction

The canonical reference set is the existing Introduction V2 and M02 comic art, including `assets/story_m02/m02_12_closing_discovery.jpg`. The visual language is a cinematic digitally painted graphic novel: recognizable Indian faces and clothing, clean dark ink contours, expressive eyes and brows, painterly gradients, realistic proportions, and controlled atmospheric lighting.

## Palette and rendering

- Use cool navy, cyan, and blue-grey shadows for invasion and Veil scenes.
- Reserve warm amber, mustard, and practical tungsten light for people, shelters, and moments of care.
- Keep color contrast legible at the game's 16:9 story-slide size.
- Use soft volumetric haze, smoke, rain, and light bloom. Keep hard-edged debris and gore out of the story art.
- Kolkata environments should read as lived-in South Kolkata: dense low-rise streets, trees, overhead cables, campus or railway details, and locally grounded signage shapes. Do not invent road geometry or embed readable text in generated art.

## Character continuity

- **Ramesh:** young Indian engineering student; tousled black hair, dark-blue overshirt, practical clothes. He is alert and resourceful, not a superhero.
- **Mira:** young Indian medical student; long dark braid, mustard-yellow kurta, calm focused expression. She organizes help and treats people.
- **Professor Sen:** older Indian scientist with silver hair, glasses, pale shirt, and a precise but increasingly worried expression.
- **Kael-Vor:** retain the established black-and-gold armored conqueror design. Use him sparingly before the finale.
- **Vajra:** no early-campaign depiction, silhouette, name, or identifying clue in player-visible content. Create and load this character only for the final sequence.

## Composition and text

- Generate clean scene art without captions, logos, watermarks, or speech bubbles.
- Render all dialogue, narration, speaker identity, and timing in the existing StorySlidePlayer/QML overlay.
- Keep the main faces and story action away from the lower caption safe area. Prefer wide 16:9 frames and leave enough scene detail for Ken Burns movement.
- A panel should communicate one beat: who is acting, what changes, and how the characters feel. Do not make a collage stand in for multiple story moments.

## Asset acceptance

For each generated or reused panel, record its scene purpose, character references, deck ID, image path, and dialogue link in the storyboard. Check face/clothing continuity, composition at 16:9, absence of unwanted text, actual image loading, and story timing. Generation alone does not count as integration or verification.

## Current coverage

Opening V2 and M02 have multi-panel illustrated decks. M04, M08, and M16 each have an integrated campaign panel using the same deck-capable `StorySlidePlayer`. `assets/story_final/m18_final_escape_v1.png` supports the existing M18 ending deck. M03, M05–M07, M09–M15, and M17 still need dedicated illustrated sequences; the final Vajra artwork is deferred until the finale implementation stage.
