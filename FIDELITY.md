# Chrono Trigger scene review

Use the revised downstairs of Crono’s house at `585b0b5` as the reference for how much of the original to keep. A player should be able to follow a SNES walkthrough by sight. Check the five counter bays, the gap beside the stair landing, the dish on the table and the weave under it. A new interpretation of the lighting must leave details like these legible.

## Sign-off

Capture the same update with the enhanced view on and off, using the same game data, inputs, camera scroll and aspect ratio. Keep a wide frame, a close interaction and a frame with movement or dialogue. Check a phone-sized copy and inspect the original pixels at full size. Score each row at full, half or zero credit for complete, partial or failed work. Require **90/100 per location** and pass every mandatory check. Log the map, update, score, reason for any deduction and a comparison. Never average a weak room into a passing route.

| Points | What earns full credit |
| ---: | --- |
| 25 | **Layout**. Count doors, steps, furniture, trees and paths. Compare footprints against the source map in tile coordinates. Trace the walk between landmarks. Preserve empty spaces, gaps and asymmetry. |
| 25 | **Cartridge artwork**. Inspect the motifs, outlines, repeated tiles and colour families at the focus plane. Use the live tiles, palette and flips. Animated water, doors, switches and opened chests must follow game state. |
| 15 | **Depth**. Inspect two positions while moving. Walls rise above floors, steps climb, props have recognisable profiles and foreground objects pass in front in the same places. Look for stretched faces and floating feet. |
| 10 | **Light**. Name the source in the scene. Shadows start at the foot of the caster. Compare lit and shaded swatches. Keep dark doorways readable and highlights out of the dialogue. |
| 10 | **Focus and framing**. Keep the player, nearby details and exit cues sharp. Check foreground softness and distant haze at both scroll limits. No duplicate rooms or exposed map edges. |
| 15 | **Play**. Enter and leave in both views. Talk, fight, collect items, save and reload where allowed. Check party followers, dialogue, transitions and original-view switching. Compare story timing and audio on a deterministic replay. |

A changed walkable route, misplaced interaction, substituted landmark texture, obscured prompt, broken event or game-state difference blocks sign-off regardless of score. Preserve the native compositor for unsupported effects. Record any such cut in the review. An untested check stays open.

## Required views through Marle’s return

| Location | Inspect in both views |
| --- | --- |
| House and fair | Curtains before and after opening, downstairs table and stairs, fountain, bell, candy queue, both Telepods and Gate. |
| Truce Canyon | Landing clearing, both banks of the bridge, river below the planks, two ladder runs, foliage and south exit. |
| 600 AD road | Canyon, village, forest entrances, castle and Cathedral. Verify that no present-day cottage appears. |
| Guardia Forest | Path bends, roots, overlapping crowns, party shadows, battle handoff and both entrances. |
| Castle | Guards, carpet, throne dais, east stair landings, corridor door, twin windows and purple bed. Check the first disappearance and revisit after the rescue separately. |
| Cathedral | Stained glass, altar, organ, pews, hidden opening, candle brackets, gallery stairs, switches, spike lanes, second organ, sanctuary and Queen Leene. |
| Return | Leave the sanctuary, follow the castle events and go back upstairs. Confirm Marle is present again after the rescue. |

## Evidence from the 600 AD pass

The update numbers below come from one uninterrupted 179,000-update new game using the English script and controller input with run-ahead disabled. The Linux test skipped presentation between samples. A separate set of paired Vulkan captures uses both rendering modes and includes checkpoint replays. Match the event when comparing those images with a continuous playthrough, since loading a checkpoint pauses the game briefly.

| Map | Update | Review evidence |
| --- | ---: | --- |
| 113, 112 | 28,020 and 32,137 | Arrival in the clearing and entry to the canyon. The bridge sits above the river, and the ladder still meets the right bank. |
| 497, 119 | 35,793 and 36,247 | Medieval overworld and forest entrance. The road matches the coastline and the party passes behind the crowns. |
| 120, 468, 122 | 43,455 to 47,079 | The carpet leads between the guards to the stair tower. The room keeps the two windows, bed, table and floor space in front of Marle. |
| 122, 120 | 51,467 and 59,160 | Marle disappears, then Lucca joins. The intervening flashback on map 108 uses the original view. |
| 129, 130 | 69,227 and 86,328 | Stained glass and altar visible behind the party. The organ opens the way into the gallery. |
| 131, 132 | 99,273 and 139,479 | Both switches and the second organ allow the party through to the last passage. |
| 198 | 151,755 to 169,992 | Yakra appears on the landing. The party completes the encounter, frees the Chancellor and rescues Leene. |
| 120, 468, 122 | 171,333 to 174,343 | Leene is back at court. Retrace the east stair to the same room. |
| 122 | 178,344 | Story progress reaches 33. At 179,000 the player has control. A separate walk after the conversation shows Lucca and Marle following Crono. |

These are development checks. Full release scores remain open pending a normal in-game save and reload, a full-route stereo comparison in both modes and a Metal review. Use [the test instructions](TRUCE.md#test-the-story-route) and the scorecard below. Keep screenshots and private game data outside the repository.

## Per-location scorecard

| Map and update | Layout /25 | Artwork /25 | Depth /15 | Light /10 | Focus /10 | Play /15 | Total /100 | Blockers, deductions and comparison |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Location, revision, renderer | | | | | | | | |
