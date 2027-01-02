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

## 1000 AD before the first Gate

Review baseline `2747ddb`. The English new-game replays cover **30 distinct playable field IDs** plus overworld 496. The presentation-only intro and name entry stay native. The first arrival in 600 AD is outside this review. A field ID can contain multiple rooms.

| Region | Fields | Controller evidence |
| --- | --- | --- |
| Crono’s home | 2, 1 | Wake up, cross the upstairs landing, speak to Mom and leave |
| Truce | 15, 16, 12, 17, 13, 14, 18 | Both residences, the inn and its landing, market, both manor floors and ticket office |
| Lucca’s house | 4, 3, 10, 9 | Workshop, hallway, both bedrooms and the rear room on field 3 |
| Guardia | 19, 20, 21 | Walk through the forest to the east clearing or out the north exit. The guards in the castle send the party back before the other castle exits can be used. |
| Zenan Bridge and Porre | 32, 55, 54, 53, 50, 51, 52, 56 | Both ends of the bridge, the inn, market, Snail Stop, both manor floors, residence and ticket office. The Truce ferry also reached 56. |
| Millennial Fair | 5, 434, 439, 6, 7, 8 | Lower square, Tent of Horrors, bell, Gato, dance platform and Telepod. Revisit the lower square with Marle, then return to the exhibit. |

The free-walking scan found 1,314 reachable 8-dot positions around Truce and Porre with 17 distinct destination fields. The separate pocket north of the forest had 22 positions and two destinations, the forest and castle. Several signs lead to the same field. Access comes from replaying inputs. The scan is a cross-check for overlooked routes. It cannot certify every story state, item or minigame.

### Measurements to repeat

| Cue | Evidence and result | Check |
| --- | --- | --- |
| Residential cap | Sets 2 and 38 use structural cell 737. On field 3, four half-tile columns ending at stair joints 317 and 318 over course 66 yield 56 dots. The rear room yields 72. | Updates 7,130 on the west bedroom branch and 7,500 on the rear branch. Splitting at a full row of fill keeps the second room out of the first measurement. |
| Inn wall behind beds | At Porre inn the closed bed area extended a naive count to 112. The window apron follows the same courses, including 90 to 106, as the other residential windows. The supported distance is 56. | Update 7,300 on the Porre inn branch. Reject any measurement through the beds. |
| House and castle | The house uses its existing meshes. The wall samples are 64 upstairs and 72 downstairs. The upstairs window and sill require at least 66. Castle layout 66 has a measured span of 104 above the existing 64-unit landing. | Compare the upstairs stair opening and kitchen sightline. Check all edges of the castle approach. The guard event limits how far this route can test. |
| Fair stalls | The two squares contain two-column signatures. Verify the next row before replacing the painted footprint. Source cloth comes from the matching stall. At update 6,724 on the tent branch, Crono stands behind an awning. | Compare the feet and the visible head in motion. The previous renderer drew the whole figure over the fabric. The strings of flags across the entrance had no source art and were removed. |
| Fades | On the opening walk, world control begins at 5,972 even though the world is already visible at 5,942. Control ends at 6,261 and the last visible frame is 6,276. | Inspect 5,960 and 6,266. The renderer must remain active on both. The ferry branch checks 2,095 visible world frames, including scripted travel. |

### Limits of this pass

The opening through update 28,200 matched story timing and stereo output in the two modes. All 22 optional branches were reached and checked for enhanced drawing on Linux. Vulkan screenshots compare the original and new renderings at the same input updates. The household, village, measurement and Guardia geometry tests also passed.

The existing house, large tents, trees, fountain and bell arch retain hand-built components. The town pass lifts selected repeating fittings. Unrecognised items retain the two painted priority bands. Contact shading is approximate. This is a coverage and rendering review. Per-location scores, every NPC and minigame state, save restoration and Metal testing remain open.

### Divider and fair review against `97c03b4`

The previous comparison missed extra scenery beside the bell and a partially visible Gate before the event. The second review inspected the 40 original and enhanced pairs at phone size, with full-size checks of the reported problems. These are visual checks of selected updates, with no new location sign-offs.

| Evidence | Rule and result |
| --- | --- |
| Interior fill | Sets 2 and 38 contain 76 and 68 uses of cell 737. Set 4 contains 58 uses of 689. In each set all occurrences share the foreground palette and priority. Read the other cells in each matching 16-dot pattern to recognise border art. Apply opaque black only to the fill pigment. Exclude trim, transparent holes and other palettes. Partial cells and exits get no extra height. Keep the existing Cathedral ink checks. |
| Height and colour | All 20 sampled span and cap pairs across 19 interiors matched the baseline, including both rooms on field 3. Field 15 at 6,540 retained 56 dots. Field 12 at 7,450 retained 64. Field 21 at 8,700 retained 104 above a 64-dot landing. With the optional CRT filter off, the 800 by 600 Vulkan capture was pure black below the residence entrance and across the inn divider. The display filter can spread adjacent light into black pixels. |
| Bell lawn, field 439 at 7,280 | The layers show two supports, small flowers and open grass. Only the two bases replace grass. The former freestanding lamps, planters and cedars had no matching objects. The mesh test checks both flanks and the gap between the bases. |
| Telepods, field 8 at 15,150, 23,100 and 27,850 | The upper machinery uses palettes 2 and 4 in front of foliage in palette 5. The first machinery row starts at dot 32. Keep new trees outside the clearing and retain both priorities. The Gate objects use sprite priority 0 even before the event. Promoting them to the actor depth buffer exposed a blue strip and obscured the traveller. Preserve the native window and sprite order for effects behind the backgrounds. Check the hidden Gate, Marle entering and Crono following. |

The entrance logs on field 5 remain painted and the near row is partly obscured. The fountain basin differs from its original surround. The eastern tables simplify the original place settings. The automatically sampled Truce rooms still lack some of the furniture geometry and directional lighting of the hand-built house. These differences remain open.

On Linux the [model and measurement tests](../../TRUCE.md#check-the-models-without-cartridges) passed, as did the English opening through 28,200 updates with matching story timing and stereo mixes. Repeat the affected route checks with the English build and `PORT_RESDIR` set as in [TRUCE.md](../../TRUCE.md#test-the-story-route).

```sh
python3 native/ct/tests/truce.py "$PWD/build/null/ct"
python3 native/ct/tests/present.py "$PWD/build/null/ct" --branch truce-east --branch truce-inn --branch lab-west --branch castle --branch tent --branch gato --branch dance --jobs 2
```

### Residential conversion

Compare against `adc83f0` on Linux, Vulkan, English data, 800 by 600, CRT enabled. [Run the three views](../../TRUCE.md#inside-cronos-house) with the same input recording. All 15 house frames in reference mode matched the saved pre-change pixels exactly. The live game remains the reference for contents and timing.

The renderer reached 20 distinct fields using residential sets 2 and 38 through ordinary input recordings. Nineteen entered the generated path. Fields 1, 2, 13 to 18, 52 to 54 and 56 use layout 60. Fields 50, 51 and 55 use 61. Fields 3 and 9 use 83. Fields 4 and 10 use 84. Field 12 also uses 60 but remains on the earlier measured renderer. These numbers describe renderer selection. They do not imply approval of every camera angle, interaction or object.

| Source evidence | Conversion and rejection check |
| --- | --- |
| The loaded map gives two 16-dot layers, scroll bounds, 8-dot cells and ground samples. | Measure a wall from adjacent supporting columns. Fold continuous courses at the floor line. Reject concealed corners and use the original print for unknown details. Clear the complete plan on a failed build. The cutaway compresses the black silhouette and its depth near the camera. The unprojected survey remains available. |
| Two matching rows of three kitchen tiles in either direction. Three distinct bed rows plus a footboard or solid boundary. | The oven and sink exchange sides in fields 1 and 15. Field 16 has two beds with shortened prints. Field 52 repeats the east house. Removing a counter joint or bed edge must remove that classification. Shared woodworking dimensions and texture cuts are estimates for these tile families. |
| The field 2 script changes a top joint from 270 to 320. The lower rail and recess persist. | Both states produce the same flight. A missing lower joint leaves an ordinary rail. The paired flights on field 3 rise in opposite directions from the door. Check 4,270 and 4,850 at home, then 7,130 on the lab route. |
| Window sequences on the second layer, a lamp bracket, desk lamp or threshold. | Sample live curtain brightness, project beams through the opening and test for blocking surfaces. The little wall lamp already has a painted flame. Do not light the adjacent kitchen cupboard as another window. Set 38 uses curtain numbers as flooring. The field 4 workbench at 6,730 exposed this false match. |
| Both counter ends and continuous middle tiles on two layers in seven sampled fields, including Truce Market. | The top supports the bell in field 17 at 6,640. The previous trial hid its lower half. Do not raise the aisle or the person behind the counter. Reject a gap in either row. |
| The 31-row Truce Inn view at 7,100 includes beds above a second walkable gallery. | A single support plane covered part of the gallery and rail. Use the existing measured renderer for connected rectangles over 20 rows after splitting at full dividers. This conservative limit is based on the sampled rooms. Replace it with connected storey detection before accepting the inn. |
| Fields 9 and 10 at 7,500, reached on separate lab branches. | Near clipped triangles returned invalid screen positions. Recover them from the face and camera. Check the open floor beside each flight for bright triangles and the lower corners for stray beams. |

#### Provisional house review

The scores use the [residential checks](../../FIDELITY.md#residential-benchmark) and full, half or zero credit. No location below has final approval. Play has partial credit throughout because these recordings do not establish every approach, optional conversation and save restoration.

| Field and update | Layout | Art | Structure | Objects | Light | Framing | Play | Total | Observed differences |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| 2 at 3,570, 4,270 and 4,850 | 25 | 25 | 5 | 5 | 5 | 10 | 7.5 | 82.5 | The window header sits lower than in the reference. The shaft across the boards is shorter. The rail persists through the script swap. |
| 1 at 5,030 and 5,880 | 25 | 25 | 5 | 5 | 5 | 10 | 7.5 | 82.5 | The counter, plant, stair and clock are separate. The back wall is less continuous above the cabinet and the spindles are darker than the reference. Dialogue remains legible. |
| 15 at 6,540 | 25 | 25 | 10 | 2.5 | 5 | 5 | 7.5 | 80 | The mirrored kitchen holds. The bright bed loses headboard detail, the left chair is close to the crop and several small items are still part of the tabletop print. |
| 16 at 6,600 | 25 | 25 | 5 | 5 | 5 | 10 | 7.5 | 82.5 | Two shortened beds and a wider table use the same shapes. Check the footboard cut and the bright patches along the southern aisle. |

The supported spans were 64 dots upstairs (4 of 13 columns), 72 downstairs (8 of 17), 56 in the east home (6 of 18) and 56 in the west home (13 of 21). Frames require clearance of 66, 72, 64 and 64 respectively. The frame dimensions are modelling decisions. The original ground and sprite priority data do not contain these dimensions.

#### Reproduction

Use the English build and environment from [the route guide](../../TRUCE.md#build-on-linux). Run its standalone model, measurement and interior tests. The interior test also ran with address and undefined behaviour sanitizers. The tests cover the shifted and reversed kitchen, repeated and truncated fittings, the moving stair joint, two windows, the workbench floor, an empty material sheet, support under the bell, source changes and the light limit.

```sh
ninja -C build/linux ct
ninja -C build/null ct
export PORT_RESDIR="$PWD/build/null"
python3 native/ct/tests/truce.py "$PWD/build/null/ct"
python3 native/ct/tests/present.py "$PWD/build/null/ct" --jobs 3 \
    --branch truce-east --branch truce-west --branch truce-inn --branch truce-market \
    --branch lab-east --branch lab-west --branch porre-residence
python3 native/ct/tests/present.py "$PWD/build/null/ct" --jobs 4 \
    --branch truce-manor --branch ferry --branch lab-rear --branch porre-inn \
    --branch porre-market --branch snail-stop --branch porre-manor --branch porre-ticket
```

Both builds and the standalone checks passed. Through the first Gate, the 28,200-update English replay matched story timing and stereo mixes exactly. All 15 optional branches above passed. The two Truce homes and Porre residence also passed a second run with minimum fixture counts and exact window and lamp counts enabled. The three-view comparison uses matching English inputs and updates. Only the sampled views were inspected. The 13-page phone report, source captures and game data stay outside Git.

### Connected floors and window clearance

This pass supersedes the Truce Inn exception above. The comparison uses `12a690f` as the previous build. All 20 residential field IDs reached in the earlier sample now select generated geometry. Field 3 has two observed scroll rectangles. Keep the distinction between visiting a location, recognising a room and approving its appearance. The optional routes cover samples of ordinary play before the first Gate. They do not prove every approach, return, scripted event or save state.

#### Evidence and rejection cases

- **Connected stairs.** The search of residential tilesets 2 and 38 found one right-hand return of this form, in layout 60. At the inn, the long rail ends at local x 208 with its lip at y 240. A second rail turns at the joint. On the backing, two successive diagonal tiles use 319. The ground survey sees level 2 on the diagonal, a connection to either level at each end and level 1 on the landing. The leader can also stand on level 1 downstairs. Level numbers alone cannot measure the rise.
- **Support.** Columns 7, 8 and 9 beneath the rail agree on six 8-dot cells of wall, including the lamp over the skirting. The joints span four 16-dot tiles horizontally. That gives a rise of 48 over a run of 64. The upper floor sits 48 dots above the dining room, with a separate surveyed wall height of 64 (12 of 28 columns) and a highest cap of 112. Steps, rails, furniture, contact shadows, lighting and actors follow the same division. Eight treads, the camera angle and the cutaway are modelling decisions. Keep the native walk and collision shapes unchanged.
- **Confidence.** One observed map is insufficient to generalise to every staircase. The same geometry test moves the assembly twice. Removing a walkable half, end connection, return joint or adjacent skirting breaks the inference. Two isolated matching columns do not qualify. A lamp between matching columns can confirm the continuous skirt. Unsupported long halls keep the measured renderer.
- **Passage.** The door at the inn has a stationary 484/486 arch on the backing. The two rows on the front change from 488/490 and 492/494 to 489/491 and 493/495 at update 7,170. The first mesh hid Crono too soon. Extending the jambs into the opening then put the tops of the posts in the guest room. Keep full-height jambs at the wall face and recess just the interior. Test the original high pixels of the arch and divider against the pose before projection. Require a coherent leaf on both rows. An empty or low-priority pixel must leave the pose visible.
- **Windows.** The original changes the top-left tile of the wide bedroom window from 61 to 58. A complete unoccupied window box identifies the open bay. Keep the opening and lintel fixed in both states. If a valid bed overlaps the bottom row, recess the glass by one cell so that the headboard clears it. An incomplete bed receives no clearance adjustment. The shared print occurs across layouts 60, 61, 83 and 84 in this route. Similar placements outside the route remain unverified. Keep rejecting the false curtain on the workshop floor in tileset 38.
- **Materials and light.** Sample stair posts and rails separately from the revealed floor. Require both the corner trim and three courses of wall for a side lamp. The inn has three side lamps and three straight wall lamps. Reduce direct glare according to the brightness of the material. In the east residence at 6,540, the region from (531,246) up to but excluding (708,475) contained 332 pixels with all three channels above 235 before this change and zero afterwards. This is a highlight check on the 800 by 600 CRT captures. The headboard also had to be visible by inspection.

#### Matched views

Use identical English inputs in original mode, the previous default and the new default. The separate hand-built house remains available with `CT_TRUCE_REFERENCE=1`. The 15-page phone comparison, original prints and game data stay outside Git. Review the shots at 800 by 600 and reduced size. The inn run includes entry at 6,550, the approach at 6,850, steps at 6,920 and 6,940, the turn at 7,010, the landing at 7,100, the closed door at 7,140, the crossing at 7,180, 7,200, 7,210, 7,220 and 7,230, and the bedroom at 7,250 and 7,450. On the way out check the door at 7,550, the rail at 7,760 and the street threshold at 8,070. The field changed to 496 at zero brightness at 8,087 in both modes. The enhanced overworld was active from brightness one.

| Field and update | Layout | Art | Structure | Objects | Light | Framing | Play | Total | Observed differences |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| 12 at 6,550 to 8,070 | 25 | 25 | 10 | 2.5 | 5 | 10 | 7.5 | 85 | The lower rail is dark. Some counter details and dishes are still printed. The rail crosses the climbing pose, the sofa clears the steps and the door conceals the transition in both directions. |
| 2 at 3,570, 4,270 and 4,850 | 25 | 25 | 10 | 5 | 5 | 10 | 7.5 | 87.5 | The header and sill stay aligned. Light on the desk and at the edge of the opening still differs from the hand-built reference. |
| 1 at 5,030 and 5,880 | 25 | 25 | 5 | 5 | 5 | 10 | 7.5 | 82.5 | More of the railing is visible. The cabinet line remains uneven and the far side of the recess looks dark. |
| 15 at 6,540 and 52 at 7,400, each | 25 | 25 | 10 | 2.5 | 10 | 5 | 7.5 | 85 | The headboard clears the window. Table details remain on the surface. The left chair is close to the crop. |
| 16 at 6,600 | 25 | 25 | 5 | 5 | 10 | 10 | 7.5 | 87.5 | More detail survives on the sunlit table. The two footboards still meet the near cutaway tightly. |
| 3 at 7,130 | 25 | 25 | 10 | 2.5 | 5 | 10 | 7.5 | 85 | Both flights have matching rails. The baskets are still painted and the recess is dark. |

The inn recording includes the return trip. Play scores remain partial pending the remaining approaches, optional interactions and save restoration where available. None of these locations has final visual approval.

#### Regression runs

Use the Linux and null builds and the English data from [the route guide](../../TRUCE.md#build-on-linux). Run the standalone renderer checks in that guide and the following commands.

```sh
ninja -C build/linux ct
ninja -C build/null ct
cc -std=c11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Werror \
    -Inative/ct/src native/ct/tests/interior.c native/ct/src/video/interior.c -lm -o build/check-interior-san
build/check-interior-san
export PORT_RESDIR="$PWD/build/null"
python3 native/ct/tests/truce.py "$PWD/build/null/ct"
python3 native/ct/tests/present.py "$PWD/build/null/ct" --jobs 3 \
    --branch truce-inn --branch truce-east --branch truce-west --branch truce-market \
    --branch lab-east --branch lab-west --branch porre-residence \
    --branch truce-manor --branch ferry --branch lab-rear --branch porre-inn \
    --branch porre-market --branch snail-stop --branch porre-manor --branch porre-ticket
python3 native/ct/tests/present.py "$PWD/build/null/ct" --branch truce-inn
```

The two builds, standalone model, measurement, layer and interior checks, and sanitized interior test passed. The English opening matched story timing and both stereo mixes over 28,200 updates. The 15 optional branches passed with minimum placements and exact lamp and window counts. After extending the inn branch, the separate round trip passed with 587 visible overworld frames and all 15 brightness levels. All 19 original inn captures and all 15 hand-built house reference captures matched the saved pre-change pixels exactly. The visual comparisons use Linux Vulkan. Other graphics backends remain unchecked.

## Connected furniture and fair scenery

The previous default for this pass is `f857050`. Scope is the English game before the first Gate. We reviewed 20 generated interior fields and 11 other fields or world views. Each field has its own provisional score. The two areas of field 3 and both approaches to 32 share a field score and have separate comparisons.

### Rule evidence

Counts below come from distinct placements in the reviewed scroll rectangles. They describe coverage of these recordings. They do not predict success on unseen tilesets.

| Evidence | Inference and examples | Rejection and fallback |
| --- | --- | --- |
| A run of paired worktop and skirt tiles with front posts, corners and a narrow chain leading back to a cap or skirting | Nine transverse counters and eleven longitudinal sections across ten fields. Recognize left, right and double turns. Stop a free end at its end grain. Check the mirrored ports, the Porre Inn wall joint, the Snail Stop U and the east lab bedroom. | A missing skirt or broken post invalidates that span. A disconnected return stays in the source layer. Never extend a free end through a threshold. |
| A foreground print over a proven supporting surface | Eight dining tables in fields 1, 3, 12, 13, 15, 16, 50 and 52 plus the counter family. The lower layer supplies uncovered wood. Raise only the opaque foreground dots that win priority. Anchor flowers at the lower half, including over a joint. | An unrecognized print stays on the surface. Dropping half the bouquet clears its derived mask. The kitchen and lab sets have distinct meanings for overlapping IDs. |
| Complete chair backs, jar stems, rims and a closed or cut base | Eleven right-facing chairs, eight cane jars and eleven open baskets. A paired basket and a cane jar cut by solid fill occur in the lab hallway. Match the body in the correct tileset before accepting a cut base. | An orphan back or stem does not become a chair or jar. A short shelf requires all three paired courses in set 38. Fields 4 and 10 use it. A fourth paired course selects the taller cupboard. |
| Recess under a rear wall, stair joint, surviving rail and adjacent solid cut | Both upper manors, fields 14 and 51. Shorten earlier wall runs at the opening. Use the same length for geometry and the sampled print. Sample treads from the surviving rows. | Without the cut and matching joint, leave the original floor visible. A normal four-row stairwell keeps its own handrail. Clip the footboard only where the last bed row meets a solid cut. |
| Cap, trunk and foot in adjacent 8-dot cells | The lower square includes 66 complete three-cell post candidates in the source scan. Resolve each independently, including staggered offsets, sample the local grain and expose the live backing. Two 3 by 2 wooden bench prints replace the former extra stone rails. | Keep truncated posts or a half-bench on their original layer. Preserve the route across the steps. A missing print slot leaves the source in place. |
| Complete objects split across layers | One fountain has a 4 by 3 basin below the front stem. Two 3 by 3 banquet tops have different live settings. A six-row bell surround has two piers and a clear centre. Match the projected clearance to the hanging actor at the chosen pitch. | A missing corner, foot or pier prevents replacement. Test the upper square and the adjacent clipped view separately. The bell remains a game actor. No invented lamps or table settings. |

The large tents and tree groves still have authored anchors. The staggered fence rows showed that the near crowns obscured both the entrance paving and the posts. The foreground grove setback is specific to the existing fair model. Recheck field 5 at 6,350 and 6,560 before generalising this exception. The field-specific model library still needs a new source signature before applying its patterns to another tileset.

### Static cross-game survey

[The survey](../../native/ct/tests/room_survey.c) uses the engine's English data reader, the walking code at the four cell centres and the same room recognizer as the renderer. It checks all 512 records and selects the two supported residential tile sets. The local English file had 35 eligible records across eight layouts. All 35 could be scanned. The 435 candidate placements reduce to 380 distinct combinations of layout, position and kind because fields can share a layout. Only 20 of the 35 records were in this play review.

The additional candidates include counter turns on fields 35, 39, 62 and 345, plus a short bookcase on 345. Only fields 14 and 51 had the short landing signature. These are places to check before accepting another use. The survey uses the initial limits and overlapping windows for a tall map. It cannot resolve a script-selected subroom, a moving tile, route access or the physical wall height. The CSV stores field and layout IDs, tileset, inferred kind, position and size in source dots. Keep it in the local build directory.

### Per-location estimates

The mobile comparisons use the same English update, original view, previous default and Linux Vulkan candidate. H refers to the interiors PDF and F to the fair and roads PDF. The comparison files and game data stay outside Git.

Scores follow [the existing weights](../../FIDELITY.md#sign-off). Layout, artwork, architecture, light and focus are visual judgments on the sampled views. Partial objects means that some details are still painted or grouped. Every location receives partial play credit because the route recordings do not establish every optional interaction, reverse traversal and state. The final column names an outstanding check for each. **These are provisional scores. Final approval remains open.** No new field is certified by an aggregate score, a fixture count or a successful replay.

| Field and location | Comparison and update | Layout | Art | Structure | Objects | Light | Focus | Play | Total | Evidence and remaining checks |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| 2 Crono’s bedroom | H1 at 4,270 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The desk, basket and landing rail stand clear in both curtain states. Recheck the return to bed. |
| 1 Crono’s kitchen | H2 at 5,880 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The cupboard line is level and the plant has one footprint. Check the cat and chair from both sides. |
| 15 Truce east home | H3 at 6,540 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The left chair stays inside the frame. Check passing behind the seated figure. |
| 16 Truce west home | H4 at 6,600 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | Both footboards clear the black edge. Check walking between the occupied beds. |
| 12 Truce Inn | H5 at 6,550, H6 at 6,940, H7 at 7,250 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The rail clears the upper doorway. Some stock behind the clerk remains printed. Check an overnight stay. |
| 17 Truce market | H8 at 6,640 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The cane jar and counter have depth. Shelf stock shares a surface. Check a purchase and exit. |
| 13 Truce manor, lower | H9 at 6,540 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The stair and open gap stay distinct. Pictures still share a wall panel. Check the return from upstairs. |
| 14 Truce manor, upper | H10 at 7,210 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The well stays open below the rear wall. Dialogue is readable. Check both choices and descent. |
| 18 Truce ticket office | H11 at 6,540 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The vase crosses the counter joint. Check the return sailing and refusal branch. |
| 4 Lucca’s workshop | H12 at 6,730 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The short bookcase stands upright. Parts of the machine are still painted. Check traffic near the workbench. |
| 3 Lab hall and rear room | H13 at 7,130, H14 at 7,500 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | Both stairs and baskets have depth. Some shelf contents remain flat. Verify all returns to the hall. |
| 10 Lab west bedroom | H15 at 7,500 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The shelf is upright. Cable and scattered books retain painted depth. Check the return to the hall. |
| 9 Lab east bedroom | H16 at 7,500 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The worktop stops before the exit. Wall decorations share a surface. Check returning past the stair posts. |
| 56 Porre ticket office | H17 at 8,940 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The opposite counter turn and the ticket prompt are visible. Check the return trip after declining. |
| 55 Porre Inn | H18 at 7,300 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | Wall trim anchors the counter and flowers sit over the joint. Check overnight events and checkout. |
| 54 Porre market | H19 at 7,360 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The clerk stands behind the counter. Shelf goods remain grouped. Check a purchase and exit. |
| 53 Snail Stop | H20 at 7,360 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | Both ends turn toward the wall. Some bottles share one thin print. Check both approaches to the counter. |
| 50 Porre manor, lower | H21 at 7,380 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The kitchen trim and chairs line up. Some wall stock stays painted. Check descending and leaving. |
| 51 Porre manor, upper | H22 at 7,870 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The clipped well keeps visible treads and end posts. Check both chest interactions and return. |
| 52 Porre residence | H23 at 7,400 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The east home layout keeps its own residents. Check both routes around the table. |
| 5 Fair entrance and fountain | F1 at 6,350, F2 at 6,560, F3 at 6,900 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The benches and basin fit the original paving. Interrupted post ends are still painted. Check all vendors. |
| 439 Leene Square and bell | F4 at 7,280, F5 at 11,600 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | The arch clears the animated bell. Both supports preserve the lawn. Check the alternative pendant order. |
| 7 Dance square | F6 at 12,400 | 25 | 25 | 10 | 5 | 10 | 10 | 7.5 | 92.5 | Each table carries the original arrangement of dishes. Check the full dance sequence and departure. |
| 6 Gato’s arena | F7 at 12,780 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The fighter and turf stay visible. The pennants are still layered art. Check combat and its return. |
| 434 Tent of Horrors | F8 at 7,300 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | Both torches frame the aisle. Most recesses stay painted. Check each challenge and its exit. |
| 8 Telepod | F9 at 15,150, F10 at 27,850 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The original machine silhouettes clear the canopy. Moving parts use native layers. Check repeated demonstrations. |
| 496 Overworld and ferry | F11 at 5,960, F12 at 7,720 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The shoreline and ferry route align. Distant landmarks retain flat details. Recheck optional return approaches. |
| 19 Guardia Forest | F13 at 6,870 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The fork is clear under the canopy. Some trunks share a surface. Check battle returns on both paths. |
| 20 Forest clearing | F14 at 8,740 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | The opening remains clear. Foliage is still layered. Verify the return from the far edge. |
| 21 Guardia Castle gate | F15 at 8,700 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | Both guards and their refusal remain readable. The gate trim is painted. Check repeated refusals. |
| 32 Zenan Bridge | F16 at 6,800, F17 at 6,900 | 25 | 25 | 10 | 2.5 | 10 | 10 | 7.5 | 90 | Both approaches preserve the crossing. Rail hardware stays on the timber. Check both exits with followers. |

### Verification for this pass

- The Linux Vulkan and null builds passed. The standalone model, measurement, layer, geometry and sanitized interior tests passed. DXIL was not built because the Linux image lacks DXC.
- All 22 branches of the existing English controller replay reached their expected destinations, including the inn return, both bridge ends, the guard refusal and the ferry. The opening replay matched story timing and both stereo mixes over 28,200 updates. This replay ran during development. Later changes to the lab, worktops and fair were checked with targeted replays and Vulkan captures.
- The capture harness used the same recordings with extra movement and dialogue, 800 by 600 output and the same CRT setting. There were 141 matched triples across 23 recordings. The map, story, world position, control, dialogue, brightness and scroll trace samples matched across all three versions. The mobile review selects 40 triples. The full set was used for trace checks, with visual inspection of selected frames.
- In the local verification build, call the game's quick save and load routines at selected updates, using isolated save directories with the same display settings. Compare the next rendered image byte for byte with uninterrupted play. All 83 sampled frames matched. The sample covers home, the inn and its exit, both lab branches, the ferry, Snail Stop and the opening fair route. This tests immediate same-build restoration. It does not cover every slot, different builds or a later return after changing the state.
- The additional movement recordings and quick-load probe were local review tools. The repository checks below cover synthetic broken patterns, the prototype and generated meshes, the entrance counts and the ordinary controller routes. Keep the review captures external.

Run the standalone checks from [the route guide](../../TRUCE.md) and the sanitizer command above. Run the full route suite without filtering branches.

```sh
ninja -C build/linux ct
ninja -C build/null ct
export PORT_RESDIR="$PWD/build/null"
python3 native/ct/tests/truce.py "$PWD/build/null/ct"
python3 native/ct/tests/present.py "$PWD/build/null/ct" --jobs 3
```

### Visual atlas capture check

The [capture plan](../../native/ct/tests/atlas_views.json) selected 71 updates on 23 ordinary English controller routes. Original, previous (`f857050`) and current (`d8a2559` renderer) traces matched for those updates. The 47 pre-Gate moments cover all 31 known fields and worlds and their 21 named views. Field and view entries share images. Across both eras the run yielded 69 enhanced comparisons and two original-only views, the M112 canyon battle at 32,950 and M108 at 57,500. Both are explicitly labelled. No score or approval changed.

The [visual atlas commands](scene-catalog.md#reproducing-comparisons) reproduce the selection from the local data. The English opening test in [TRUCE.md](../../TRUCE.md#test-the-story-route) matched story timing and stereo output for 28,200 updates. The media checks covered all 69 lossless inspection planes and all 736 tracked placement crops. The browser checks covered the two standalone editions at 360, 390 and 1024 CSS pixels in Chromium. These checks cover selected moments. Live fade boundaries, individual occluder motion, restore tests and visual sign-off remain separate.

### Fair roof automation after `2bbcf01`

The [renderer experiments](renderer-experiments.md) supersede the earlier manual tent placement note. The seven tent origins now come from the live map layers and support columns. The grove positions remain authored. The 54 matched frames held their previous appearance, including the unresolved cart overlap on M005. The geometry tests include displaced tents, a missing support, missing lining and clipped ends.

<a id="before-the-first-gate"></a>

## Before the First Time Jump

Compared the English original, `7db76c4` and `a671d4f` at 52 matched updates across all 31 known pre-Gate locations. The opening and 23 detours include the castle refusal, both ends of Zenan Bridge, the ferry, Porre on foot and the Fair side events. The [capture plan](../../native/ct/tests/atlas_views.json) records each route and update. Five additions cover Crono getting up, three views of the balloon cart and the walk to the Porre ticket office. Later eras are outside this review.

### What changed

- **Blanket and actors.** For an eligible projected actor, test the earlier sprite pieces at the original pixel before testing background priority. An earlier opaque piece can hide a later piece even when the background covers that first piece. Reversing the projection preserves flipped art and holes. The independent count on M002 found 272 of 402 opaque dots hidden at updates 3,570 and 4,270, then 198 at 4,400, 55 at 4,430 and zero at 4,440. The last two were additional probes. The renderer uses no time or character test. Missing art, invalid sizes and disjoint pieces contribute no mask.
- **Beds.** Keep the edging of the source quilt separate from the linen on complete three-by-four beds and three-by-three beds clipped by a divider. Check M002, M009, M010, M012, M014, M015, M016, M051, M052 and M055. A static match in a shared layout does not establish a visible bed in every window.
- **Fair displays.** In tileset 0, match the two awning columns and the paired rail three or four rows down. Read the one or two merchandise rows between them from each display. Exclude the extra fold of fabric. Layout 77 has nine displays on M005 and layout 78 has eleven on M439. Missing rails and broken pairs retain their source painting.
- **Balloon cart.** Require the balloon, pots, axle, wheels and backing boards across both layers. Split the silhouette into separate planes and keep holes transparent. Loose pots or a missing wheel or board fail the test. On M005 compare the approach on `tent` at 6,990, the retreat on `cart` at 7,030 and the foreground crossing at 7,230. The pots now cover Crono behind the cart and the wheels stay behind him in front. Perspective still shifts the projected edges slightly.

The static survey checked 45 records with tilesets 0, 2 and 38. Reused Fair layouts added 71 stall references and three cart references to the inventory. M080, M252, M081, M270 and M398 are static matches only. Count each physical display once within a layout.

### Verification and remaining work

Use the [Linux setup](../../TRUCE.md) and a compatible build of `7db76c4` in `build/baseline`. The focused command below reproduces the separate capture and quick reload passes with the same plan.

```sh
ninja -C build/linux ct
ninja -C build/null ct
PORT_RESDIR="$PWD/build/null" python3 native/ct/tests/truce.py "$PWD/build/null/ct"
PORT_RESDIR="$PWD/build/null" python3 native/ct/tests/present.py "$PWD/build/null/ct" --jobs 3
python3 native/ct/tools/atlas_build.py build/linux build/atlas --pre-gate --previous build/baseline --restore
python3 native/ct/tests/atlas_test.py
python3 native/ct/tests/scene_catalog_test.py
python3 native/ct/tests/atlas_browser.py build/atlas/phone.html
```

All 23 branches passed. The opening kept identical timing and stereo mixes through 28,200 updates with view switching. Linux Vulkan rendered 27 generated room frames, 22 other field frames and three world frames without fallback. Route traces, actors, footprints and diagnostic planes matched the prior build. Of 52 full 800 by 600 images, 22 were identical, six differed by just 1 to 89 pixels and 24 showed substantial changes across 12 fields. The small differences are excluded from the improvement count. Reviewed the three-way comparisons at phone size and inspected affected details at capture resolution.

All 52 quick reloads matched uninterrupted play in the recorded state, geometry, image and inspection planes. The harness reloads immediately before each chosen update. Leave the broader 83-frame transition suite, paired checks past the next crossing and manual menu returns open under `ct-checks.2`.

The 31 location scores remain provisional. Nineteen have 90 and twelve have 92.5. The 23 named views carry separate evidence. Check the extra gallery visible at Truce Inn, the upper wall at M004, painted fence ends and additional vendor approaches in motion before sign-off. The browser checks covered widths of 360, 390 and 1024 CSS pixels.

## World index and coverage baseline

The [world database](../../world/README.md) joins the Beads review to the original map and the live renderer's model list. This pass changes the inspection tools. The game continues to read the same live layers and use the same presentation.

The two main field layers referenced 18,000 distinct tileset and tile ID pairs across 54 sets. The active windows contained 1,132 foreground patterns with ink. The repeat scan selected 49 for inspection. Its positive signals are opacity gaps, consistently blocked ground and varied aligned backgrounds. It skips partially passable ground, fixed neighbours and matches confined to known fittings. False positives include foliage edges. Single-site artwork remains browsable.

- On layouts 77 and 78, set 0 tile 401 has twelve distinct sites over nine different backing IDs. Eleven footprints are separate from the catalogued stalls. The twelfth sits on the counter at tile (12, 17) on layout 78. Give the supporting stall priority over a floor inference. Reject a rail overlap or ambiguous parent. Other tilesets using ID 401 do not inherit this label.
- Tiles 384 and 400 add eleven pre-Gate mugs including layout 80. Five are inside display rows and six have no established support. Preserve the existing appearance until an independent conversion rule is tested. The placement inventory now includes 76 additional references across scripts and 886 total records. Reused later scripts received no new play evidence.
- The room probe matched 172 distinct geometry targets by family and source rectangle. The Fair probe matched eleven stall origins and one balloon cart in view. Offscreen models, unmatched sites, native fallback and duplicate updates earn no extra credit. The quilt and the cart have an explicit site-level visual check. The remaining object family reviews stay open.

Replayed the focused capture and restore plan from the [previous section](#before-the-first-time-jump), then ran the [database and browser checks](../../world/README.md#verification). All 52 original and enhanced frames, inspection planes and previously logged state fields matched their earlier versions. The extra market list also survived each isolated quick reload. The phone tests at 360, 390 and 1024 CSS pixels followed the pot to its supporting counter and back to the tile list. No scores or location approvals changed.

## Opening and full game coverage

The [public charts](../../README.md#conversion-progress) share one [counting method](../../world/README.md#how-to-read-the-numbers). At revision `0258b8d` the opening had 52 matched updates across 31 maps. The full plan adds 24 moments on 13 more maps, through Marle's return. The 44 sampled maps include original-only captures. Both M112 at 32,950 and M108 at 57,500 remained original. These two frames provide no model evidence.

The new replay probe checks the renderer's visible cuts for authored parts. It uses the same family lookup as the static survey, reverses scroll and requires exact bounds intersecting the native window. Empty cuts, offscreen parts, a mismatched family and a one-pixel shift earn no credit. The static inventory matched the previous export byte for byte. Replaying all 24 later frames with this probe preserved the existing state fields, enhanced images and available diagnostic planes. Across M120, M122, M129, M130, M131, M132 and M198, 63 matching observations represent 37 distinct targets. These counts describe existing geometry. No renderer, score or sign-off changed.

That baseline had 41 unlabelled repeat patterns at 264 sites. The six most common patterns cover 101 sites. Inspect complete objects, joined fragments and scenery separately. The 32 missing supports include bowls, mugs, chests and sections of stairs and railings. Of 52 unmatched 3D targets, 31 fall outside the sampled camera windows. The other 21 overlap a window, including eight pots, nine mugs and four chests. Check live visibility and placement before changing geometry. The Atlas recomputes these groups after each build.

## Opening inventory and replay evidence

Before the First Time Jump now covers 59 matched updates on the opening route and 25 detours. The private comparisons use original English gameplay, the previous renderer at `0258b8d` and the current renderer. The full report also includes the previous 24 later captures. No new later route or location approval is claimed.

| Opening measure | Baseline | Updated |
| --- | ---: | ---: |
| Labelled foreground patterns | 10 / 1,132 | 1,132 / 1,132 |
| Identified object candidates | 277 / 541 | 300 / 300 |
| Objects with support evidence | 245 / 277 | 300 / 300 |
| Eligible 3D targets matched in play | 184 / 236 | 259 / 259 |

The [repeat audit](../../world/README.md#reconcile-a-repeat-scan) retained all 264 old positions and their context crops. Of those, 137 are vegetation. Twenty positions overlap newly identified fittings, including nine pieces of cylindrical units and six table legs. The other classifications include wall bevels, log bases, cables and painted groups of shelf contents. Treating every piece as a separate object would inflate the inventory. The broader survey added 23 distinct sites across six families. All 277 previously named objects retained their eligibility. Of the classified patterns, 1,034 also appear in the starting windows of 69 later map records. Reuse establishes no new play evidence. The 16 door mats and 25 wall lights remain in the support count and outside the 3D target count.

| Source evidence | Result | Rejection and fallback |
| --- | --- | --- |
| Set 0, layouts 77, 78 and 80. The display must have a paired rail, the table must have a continuous lower surface and matching feet. | Three tables, six dishes, thirteen mugs and twelve pots. Of the pots, five rest on paving or steps, six on patterned ground cloth and one on a counter. Read the visible pixels once and restore the surface below each item. | Reject a broken foot, invalid counter backing, ambiguous support or failed print allocation. Preserve the painted setting. A perimeter tree hid a pot beside the narrow table at update 12,016. Leave the projected crown clear of the source goods. Mirror the outer cell in the off-map margin to avoid a dark seam beside the cart route. |
| Set 2, closed or open chest artwork on the front or exposed backing. | Eight chest sites, four newly recognized. Combine matching interaction records and room geometry at the same position. Sample the lid and latch separately. | Reject a hidden lower print and the same numbers on other sets. A chest image does not establish a possible interaction. Open and closed geometry have a synthetic state test. |
| Set 38, continuous cylinder and socket or a single basket on floor type 161 or 163. | Four workshop cylinders and four additional baskets. Short and long cylinders share the curved face rule. | Keep an incomplete cable run painted. Reject the residential double basket and jar rules on the workshop set. |
| Set 2 or 38, matched stair footprint, landing edge or baluster row. Set 2 fruit bowl on exposed boards. | Link stair flights to the floor, railings to the landing and bowls to the floor. | An isolated tile number cannot establish the flight. Keep an unsupported bowl unlinked. |

The new views are Truce manor at 6,870, Porre Inn at 7,610, Porre study at 7,920, west stalls at 6,960, the Gato approach at 12,200 and 12,400, and the dance approach at 12,016. All use ordinary recorded controller input from a new game. Reverse the camera scroll and match the actual live model and its source rectangle or anchor. Reject a family mismatch, shifted origin, unlit view, native fallback or rectangle entirely outside the native camera. The two Lucca house scripts M003 and M009 share eight targets on layout 83. The east room is visible under M009. Its evidence counts once in the opening total and stays on M009 in the individual map reports.

Use the [branch and geometry tests](../../TRUCE.md#review-the-1000-ad-branches), the [three-way Atlas capture](scene-catalog.md#reproducing-comparisons) with `--pre-gate --restore` and the [database tests](../../world/README.md#verification). Compare state and brightness at every checkpoint, then require identical pixels, placement traces and diagnostic planes after quick reload. The 386 live observations collapse to 259 distinct targets. Running without captures gives zero matches. The reviewed rule count remains 2 of 259, and four of 23 named views have a visual check. Keep the 31 location scores provisional. In particular, check actor crossings, scripted chest changes and overhanging foliage in motion before sign-off.

The 25 English branch tests passed. The main replay completed 28,200 updates with the same story timing and byte-identical stereo mixes on the original and switching paths. All 59 Vulkan opening comparisons matched the recorded states. Quick reloads reproduced the placement traces, rendered frames and diagnostic planes exactly. The 30 generated residential captures passed the cap check at 555,104 wall pixels. The private phone export passed the 360, 390 and 1024 CSS pixel browser tests. The no-capture and replay database builds both passed their integration checks.
