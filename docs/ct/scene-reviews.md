# Scene review records

Use the [conversion rules](../../FIDELITY.md) for all new work. These are examples from the opening through the first visit to 600 AD. Earlier observations describe the builds named in each review.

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

The English 4∶3 comparison has 18 matched moments. Each starts with the port’s original view, followed by `fa03e5c` and the layered renderer at `71ba9c0`. The optional fourth view dims the terrain and hides the actors to show the independent pieces. Use the update numbers to reproduce each moment with [the recorded controller input](../../native/ct/tests/guardia.py) and run-ahead disabled.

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

These are development checks. Full release scores remain open pending a normal in-game save and reload and a Metal review. Use [the test instructions](../../TRUCE.md#test-the-story-route) and the [scorecard](../../FIDELITY.md#per-location-scorecard). Keep screenshots and private game data outside the repository.

## Where the height comes from

The following readings use the English field data and the route above. Coordinates are zero-based 16-dot map tiles. Sample the centre with `MapGroundAtSpot` using the tile's column and row and a local offset of 128 in each axis (eight dots). Read both background tile numbers, the four 8-dot cells per tile and the current ground after scripts run. A saved tile picture alone cannot reproduce a switch or a scripted chest.

- [Ground data](../../native/ct/src/data/field_places_tables.h) supplies two candidate movement levels per tile. The shape selects one at the queried point. Shape 0 selects A and 1 selects B. Shapes 2 to 23 split the tile along a slant, 24 to 29 divide halves or corners, and 30 indicates a ladder. These lines divide collision regions. They give no angle of ascent.
- [Movement](../../native/ct/src/field/walk_ground.c) normally treats level 0 as blocked, 1 and 2 as different storeys and 3 as compatible with any storey. The separate `apart` bit lets the leader retain an ordinary level and rejects a leader at level 3. Exits, doors, objects and chests also affect traversal.
- Ground flags set default priorities independently for a sprite's upper and lower halves. A 2 draws behind high-priority background cells and a 3 in front. [Scripts can override them](../../native/ct/src/field/field_objects.h). Each background cell also has its own priority bit. In the table, BG1 bits run top left, top right, bottom left, bottom right.
- The SNES field has no per-pixel Z-buffer or distance in world units. [The renderer](../../native/ct/src/video/fair.c) projects the authored surfaces, supplies depth to NativeSHVC within each draw list and preserves the sprite priority bands. Traversal stays with the game.

| Map · update | Tile (x, y) | BG1 / BG2 | Shape · A/B → centre | Upper/lower | BG1 bits | Observation |
| --- | --- | --- | --- | --- | --- | --- |
| 131 · 99,560 | (22, 33) | 353 / 327 | 0 · 1/0 → 1 | 3/3 | 0000 | Upper landing |
| 131 · 99,560 | (22, 36) | 368 / 0 | 0 · 1/0 → 1 | 2/2 | 0000 | Top of the steps |
| 131 · 99,560 | (22, 41) | 368 / 273 | 0 · 1/1 → 1 | 2/2 | 0000 | Bottom of the steps |
| 131 · 130,880 | (19, 21) | 366 / 0 | 0 · 1/1 → 1 | 3/2 | 0000 | The halves have different priorities |
| 131 · 102,410 | (22, 23) | 250 / 323 | 0 · 0/0 → 0 | 2/2 | 0000 | Raised spikes |
| 131 · 130,880 | (22, 23) | 249 / 323 | 0 · 1/0 → 1 | 2/2 | 0000 | Retracted spikes |
| 131 · 130,880 | (26, 19) | 510 / 321 | 0 · 0/0 → 0 | 2/2 | 0000 | Closed chest, entry 2 |
| 131 · 132,360 | (26, 19) | 511 / 321 | 0 · 0/0 → 0 | 2/2 | 0000 | Open chest, same footprint |
| 131 · 130,880 | (14, 20) | 16 / 32 | 0 · 0/0 → 0 | 2/2 | 1111 | Solid fill, four cells of 387 |
| 130 · 86,860 | (53, 40) | 503 / 112 | 24 · 1/0 → 1 | 2/2 | 1111 | Arch above four cells of 387 on BG2, door flag clear |
| 132 · 150,745 | (4, 41) | 360 / 299 | 24 · 1/0 → 1 | 2/2 | 1110 | Left rail, left half blocked |
| 132 · 150,745 | (8, 41) | 337 / 323 | 0 · 1/0 → 1 | 2/2 | 0000 | Adjacent carpet |
| 122 · 175,720 | (34, 49) | 234 / 0 | 1 · 1/0 → 0 | 2/2 | 1111 | Castle fill, four cells of 689 |

### Geometry decisions at `7a5a8d0`

- Castle maps 120 and 122 use tileset 4. Cathedral maps 129 to 132 and 198 use tileset 11. [The wall rule](../../native/ct/src/video/guardia.c) uses the known cell family and the visible palette index, including selected partial corner tiles. A lower-layer fill can extend the cap only under the verified blank tile combination. A dark opening under the gallery arch stays open even though it has no door flag.
- The elevation of a solid wall top is 168 throughout these interiors, independent of the screen row. The centre staircase on map 131 rises 36 units. On map 132 the deck is at 0, and the masonry meets it at x = 88 and 168 through y = 664 before descending to -34. These are rendering choices based on the artwork. No such measurements appear in the flags.
- [Chest tile changes](../../native/ct/src/field/map_tile_changes.c) select the cover at run time. Both purple chest profiles keep the front foot fixed. The closed lid peaks 14 units above its base and the open lid reaches 15. On map 198 the scripted left chest at (3, 9) changes from 510 to 511 between 153,930 and 169,000 with no ordinary chest entry. The right chest at (12, 9) remains 510. Map 122 also uses 510 but has different art on the two layers, so it retains a separate fitting.
- The Linux Vulkan review redrew 79 saved updates. Map, progress and scroll matched the original and `71ba9c0` for all 79. The unaffected stair tower and four non-field frames matched the preceding build pixel for pixel. AddressSanitizer and UndefinedBehaviorSanitizer on the two changed renderer modules produced identical pictures with no reports. The fixed camera check raised 28 of 36 spike cells at 102,410 and zero at 130,880 and 132,360. A wall overlay checked the near edge, sides, shared partitions and gallery opening. This pass did not repeat the full audio route, normal save and reload, or Metal check. No whole-game sign-off is implied.
