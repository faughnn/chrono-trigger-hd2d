# Chrono Trigger scene review

Use the revised downstairs of Crono’s house at `585b0b5` as the reference for how much of the original to keep. A player should be able to follow a SNES walkthrough by sight. Check the five counter bays, the gap beside the stair landing, the dish on the table and the weave under it. A new interpretation of the lighting must leave details like these legible.

## Sign-off

Capture the same update with the enhanced view on and off, using the same game data, inputs, camera scroll and aspect ratio. Keep a wide frame, a close interaction and a frame with movement or dialogue. Check a phone-sized copy and inspect the original pixels at full size. Score each row at full, half or zero credit for complete, partial or failed work. Require **90/100 per location** and pass every mandatory check. Log the map, update, score, reason for any deduction and a comparison. Never average a weak room into a passing route.

| Points | What earns full credit |
| ---: | --- |
| 25 | **Layout**. Count doors, steps, furniture, trees and paths. Compare footprints against the source map in tile coordinates. Trace the walk between landmarks. Preserve empty spaces, gaps and asymmetry. |
| 25 | **Cartridge artwork**. Inspect the motifs, outlines, repeated tiles and colour families at the focus plane. Use the live tiles, palette and flips. Animated water, doors, switches and opened chests must follow game state. |
| 10 | **Architecture**. Trace the carpet edges, corners and masonry while moving. Straight edges may converge with perspective. Reject bends, extra steps, rounded corners on square posts and walls that climb with nearby stairs. |
| 5 | **Independent objects**. Check bases and silhouettes. A vase sits on a tabletop. A rail has air between its posts. Verify that raising a prop leaves a continuous floor and does not change the wall behind it. |
| 10 | **Light**. Name the source in the scene. Shadows start at the foot of the caster. Compare lit and shaded swatches. Keep dark doorways readable and highlights out of the dialogue. |
| 10 | **Focus and framing**. Check geometry before blur. Keep the player, speakers, nearby details and exit cues readable. Use gradual focus changes across scenery and actors. Inspect both scroll limits for duplicates or exposed edges. Keep text sharp. |
| 15 | **Play**. Enter and leave in both views. Talk, fight, collect items, save and reload where allowed. Check party followers, dialogue, transitions and original-view switching. Compare story timing and audio on a deterministic replay. |

A changed walkable route, misplaced interaction, substituted landmark texture, obscured prompt, broken event or game-state difference blocks sign-off regardless of score. Preserve the native compositor for unsupported effects. Record any such cut in the review. An untested check stays open.

## Layering checks

For a revision, keep three views of each moment in the same order. Capture the port’s original view, the previous revision and the candidate. Record the revision and the playback position. For this pass the comparison baseline is `fa03e5c`.

1. Inspect both source layers separately. Use the ground flags to locate paths and interactions. Storey numbers describe connectivity. Choose physical heights from the artwork. Never raise every blocked tile as a wall.
2. Verify the party’s feet on landings, ramps and treads. Compare the upper and lower halves of each sprite against the original foreground while approaching and passing rails, pews and doors. A high-priority tile must respect the game’s sprite priorities.
3. Check closed and open states of interactive objects. Inspect the floor under lifted art and check that shared motifs still join across layer boundaries. A duplicated object, a visible hole, a false step or a broken overlap blocks sign-off.
4. Repeat while scrolling with the light and focus effects enabled. Verify the silhouette of fine details such as rail finials at phone size.

| Scene | Details to check |
| --- | --- |
| Royal Welcome and throne room | Distinct rail posts with round finials, square corners, flat carpet borders, open archway and two independent throne backs. |
| Marle’s room | Chest at (36, 43), pot above the table, upright wheel and bed frame. Compare both visits, including the reunion dialogue. |
| Cathedral | Keep the glass light. Check both organs against their columns, the composite altar, pews, side walls beside the lower stairs, switch-operated spikes, the passage edge and balusters, and the two sanctuary chests. Trace the continuous paving between the rugs. |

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

## Layered interior review

The English 4∶3 comparison has 18 matched moments. Each starts with the port’s original view, followed by `fa03e5c` and the layered renderer at `71ba9c0`. The optional fourth view dims the terrain and hides the actors to show the independent pieces. Use the update numbers to reproduce each moment with [the recorded controller input](native/ct/tests/guardia.py) and run-ahead disabled.

| Map | Pages | Updates | What to compare |
| --- | --- | --- | --- |
| 120 | 1 to 3, 15 | 44,100 · 45,990 · 46,140 · 170,560 | Follow the rails across the landing and down the stairs. Check both throne backs against the carpet after the rescue. |
| 122 | 4, 16 to 18 | 48,730 · 175,720 · 175,900 · 178,820 | Compare the pot and table, the chest against the paving, the bed frame and the wheel through both visits. The two window centres are at map x = 624 and 688. |
| 129 | 5 to 7 | 69,560 · 69,780 · 86,300 | Trace the aisle between the six pews. Compare the altar and organ before and after the hidden door opens. |
| 130 | 8 | 98,460 | Follow the gallery rails and stair edges. |
| 131 | 9 to 11 | 99,560 · 130,880 · 132,360 | Compare both candle brackets and the flat landing. Check the lowered spikes in front of the second organ. |
| 132 | 12 | 150,745 | Check the carpet over the lower floor and the four freestanding pillars. The southern join is also visible at 139,640. |
| 198 | 13 to 14 | 153,930 · 169,000 | Check both chests and the paving between the rugs. The party covers the open left chest, so use the isolated view to inspect its lid. |

Two continuous replays had the same 48 map and story trace entries. All 79 sampled updates had matching map, progress and scroll positions. Redrawing from the saved frame data reproduced every previous and layered capture pixel for pixel in its own mode. The stair tower at 46,840 and four non-field frames at 74,000, 88,260, 115,890 and 116,140 were unchanged between builds.

A separate fixed-camera check centred the view over the second organ with actors hidden. At 102,410 the renderer raised exactly the 28 closed spike cells. At 132,360 all 36 cells were passable and none were raised. The right chest was also open at the later update. These two diagnostic views use a different camera from gameplay.

The Linux headless test ran the original and enhanced paths for 179,000 updates each. All 48 map and story entries matched, including progress 33 on map 122 at 178,344. Switching views passed the route checks. The two stereo mixes matched byte for byte over 572,799,812 bytes. That run began before the last lighting and tile selection adjustments. A separate Vulkan replay verified all 79 sampled frames with the final renderer.

These are development checks. Full release scores remain open pending a normal in-game save and reload and a Metal review. Use [the test instructions](TRUCE.md#test-the-story-route) and the scorecard below. Keep screenshots and private game data outside the repository.

## Per-location scorecard

| Map and update | Layout /25 | Artwork /25 | Architecture /10 | Objects /5 | Light /10 | Focus /10 | Play /15 | Total /100 | Blockers, deductions and comparison |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Location, revision, renderer | | | | | | | | | |
