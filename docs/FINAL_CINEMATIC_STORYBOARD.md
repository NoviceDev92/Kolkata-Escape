# Final Cinematic Storyboard — The Storm Beyond the Veil

**State:** A scripted 3D NPC confrontation, skip path, save continuation, and two-slide dawn epilogue are wired after the M18 escape route. The encounter uses the project's procedural humanoid rig and timed poses rather than bespoke alien meshes or motion-captured animation. At the end, the homeworld image becomes fully visible for two seconds, then Kael-Vor enters the existing fall pose for the three-second final beat while Vajra remains standing. Manual visual review is pending.

## Story setup

The M16 transmitter sends a narrow pulse through a gap between Anchor cycles. One unidentified response returns. The students do not know its source. M17 disables the final Anchor. M18 is an evacuation run through a temporary breach. The cinematic begins only when Ramesh reaches the boundary and the Veil flares shut again.

## Sequence boards

| Beat | Image / camera | Action, dialogue, audio | Gameplay handoff |
| --- | --- | --- | --- |
| 1. The run | Low tracking shot behind the red hatchback; fracture wave and evacuee convoy behind it; Armada silhouettes above the road. | Mira guides the convoy over radio. Sen reports that the breach is narrowing. Engine, radio static, distant thunder. | M18 escape objective remains active until the established endpoint. |
| 2. The wall returns | The car brakes at the Veil boundary. A translucent plane reforms across the road; the car is pushed back, hazard lights illuminate evacuees. | Sen: the three Anchor failures have not fully released the perimeter. The Veil is drawing power from the arriving Armada. | Lock vehicle input and begin cinematic; no forced player combat. |
| 3. Kael-Vor descends | Wide vertical camera from stranded students to a grounded 4.5 m Kael-Vor, retaining the established black-and-gold armor and glaive design. | Kael-Vor confronts Ramesh and claims the city remains within his harvest. Low-frequency score and electrical crackle. | Set characters and vehicle to a skip-safe confrontation state. |
| 4. The students hold the signal | Cut among Mira coordinating the crowd, Sen stabilizing the transmitter, Rohan protecting the data core, and student teams aligning relays from the earlier missions. | Dialogue identifies what each team does, without sudden powers. The signal is dangerous and equipment begins to fail. | Authored camera sequence and environmental event. Student actions determine stable versus strained epilogue variants. |
| 5. The storm answers | The cloud ceiling opens with lightning. A bright silhouette arrives from beyond the Veil; reveal Vajra only here, then show a distinct alien form at a scale that can face Kael-Vor. | The unknown signal's return is now understood as a response. Vajra communicates briefly; do not give a long exposition speech. | Lazy-load finale meshes, effects, voice/audio and dialogue only at this point. |
| 6. NPC confrontation | Wide, readable arena framing followed by medium shots: Vajra and Kael-Vor engage as authored NPCs. The fight uses clear telegraphs, non-gory energy impacts, irregular debris and soft VFX. Civilians remain behind the student line. | The students continue protecting the evacuation and maintaining the breach while the two alien NPCs resolve the immediate threat. Ramesh and Mira keep people moving; they do not damage or defeat either opponent. | Use a deterministic scripted combat timeline with explicit actor states; no independent player combat system is required. |
| 7. The opening holds | The Veil fractures into fading arcs; the storm settles into rain. Kael-Vor's immediate threat is ended by Vajra. | Sen confirms a safe corridor. Mira checks the convoy and calls out the remaining group count. Score resolves from tension to relief. | Return control briefly only if survivor checks or an optional rescue decision is implemented; otherwise proceed cleanly. |
| 8. Dawn / epilogue | Rain over Jadavpur streets and shelter volunteers. Revisit Ramesh, Mira, Sen, Rohan, students, and rescued civilians. | Final narration acknowledges losses and the collective rescue effort without undermining the hopeful resolution. | Select epilogue card variant from persisted total people saved. Mark campaign complete and preserve the slot. |

## Production and technical requirements

- Build the encounter with the existing cinematic/scene systems; do not create a second story renderer.
- Create and register the Vajra character, animation, voice, VFX and finale artwork only for the finale stage. Earlier player-visible content must remain spoiler-safe.
- Drive the two NPC actors through authored, deterministic states: arrival, faceoff, telegraph, exchange, stagger, final resolution. The fight must be visible and readable, not a dialogue card claiming a battle occurred. The authored timeline now includes charging, Vajra's arrival, strike exchanges, Kael-Vor's stagger, the homeworld break, and Kael-Vor's final fall pose.
- Use the existing soft VFX and irregular-shard standards; no gore, hard-edged particle spam, or cube debris.
- Every skip path must land in the same safe post-fight outcome, advance to the epilogue, and save the campaign exactly once.
- Persist the survivor total and use it to select the ending variant. The current campaign does not yet provide a reliable total, so this must be implemented before the final scene can meet acceptance.
- Validate the cinematic only after campaign story, checkpoint, and non-boss mission requirements are stable.
