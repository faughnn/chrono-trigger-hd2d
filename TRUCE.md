# From Truce to Marle’s return in 600 AD

Start a new game. The enhanced view is on by default for the opening panorama, both floors of Crono's house, the 1000 AD overworld and ferry, Truce, Lucca’s house, Guardia Forest and the castle entrance, Zenan Bridge, Porre, the Millennial Fair and the main route through Queen Leene’s rescue and Marle’s return. Click the **right stick (R3)** on Steam Deck or a gamepad, or press **H** on a keyboard to switch views while playing. Each press switches once. If you bind one of these to a game action, the other shortcut still works. The choice lasts until you quit. Set `CT_TRUCE_ORIGINAL=1` before launch to start in the original view.

Use the arrow keys to walk, **X** to interact and **Z** to cancel or run. Return confirms a name. Escape opens the pause screen.

### Steam Deck controls

Use a Steam Input gamepad layout with **Right Stick Click** mapped to the right stick button. You can also assign a rear grip such as **R4** to keyboard **H** in Steam’s controller layout. This second option works with older builds that only support H. Use one command per button.

## Play on Mac

Install Xcode with the Metal toolchain, Python 3 and the build tools. With Homebrew installed, run these commands from the directory containing this file.

```sh
brew install cmake ninja glslang spirv-cross
bash Play-Mac.command
```

The launcher fetches the pinned NativeSHVC revision into the ignored build directory. Choose your original US and Japanese .sfc files or their ZIP archives when prompted. The converter verifies both dumps. You can also put them in the ignored references directory before starting. The first conversion can take several minutes. This local build includes your private data in build/mac/ct.app. Do not share that bundle.

To build without game data from a clean checkout, use `bash Play-Mac.command --compile-only`. The **Truce macOS** workflow packages the app for Intel and Apple silicon on macOS 13 or later. Check that the run is for the revision you want. Unzip the Actions archive, then unzip **Truce-Mac.zip**. Put your converted **game.dat** next to **Truce.app** or choose it when prompted. The packaged app is ad hoc signed for local testing and has no Apple notarisation.

## Build on Linux

Use Clang, CMake 3.20 or newer, Ninja, Python 3, glslangValidator, spirv-cross and the Vulkan development headers. Put the two uncompressed files in `references/` as `Chrono Trigger (USA).sfc` and `Chrono Trigger (Japan).sfc`. From this directory, prepare the data once and check out the matching engine into an unused build directory.

```sh
sh setup.sh roms
python3 native/ct/tools/convert.py
git init -q build/nativeshvc
git -C build/nativeshvc fetch --depth 1 https://github.com/jeff-strutb/nativeshvc.git beb4c571e256dd5b59a7cddc3982976b5610b665
git -C build/nativeshvc checkout --detach FETCH_HEAD
```

Build and launch with a Vulkan-capable display.

```sh
CC=clang cmake -S native/ct -B build/linux -G Ninja -DNSHVC_ROOT="$PWD/build/nativeshvc" -DNSHVC_HOST=linux -DNSHVC_RENDER=vulkan
cmake --build build/linux --target ct
build/linux/ct
```

## Residential wall heights

The renderer measures each residential wall from the map and allows room for window frames above the supporting floor. The [wall study](docs/ct/renderer-experiments.md#fixed-72-px-walls) explains why the trial with one fixed height was retired.

## Test the story route

On Mac use `bash Play-Mac.command --check`. The following Linux commands exercise the same logic and sound without a display. The null renderer submits the scene but produces no pixels. Use the Vulkan or Metal build to check the picture.

```sh
CC=clang cmake -S native/ct -B build/null -G Ninja -DNSHVC_ROOT="$PWD/build/nativeshvc" -DNSHVC_HOST=null -DNSHVC_RENDER=none
cmake --build build/null --target ct
export PORT_RESDIR="$PWD/build/null"
python3 native/ct/tools/mac_audio_check.py "$PWD/build/null/ct"
python3 native/ct/tests/truce.py "$PWD/build/null/ct"
```

The replay uses the original English script and default controls. It starts a new game twice, meets Marle, returns her pendant, visits the lower square, stops at the candy stand, runs the Telepod experiment and follows her through the Gate. It compares map and story changes by update number, checks two R3 clicks on the overworld and two H presses at the Fair, and compares the two stereo mixes byte for byte. It uses temporary save directories. These are offline mixer tests. Check output through the speakers separately.

For the longer test, keep the same resource directory and run the following command. Allow at least 1.2 GB of temporary storage for two uncompressed stereo files.

```sh
python3 native/ct/tests/truce.py "$PWD/build/null/ct" --guardia
```

[The extended input recording](native/ct/tests/guardia.py) walks the canyon, crosses the forest in both directions, visits the castle, recruits Frog, operates the Cathedral’s organs and switches, fights Yakra and goes back upstairs. It uses ordinary controls with run-ahead disabled. The last check requires the Queen’s room at story progress 33. Reaching Marle on the first visit or defeating Yakra alone cannot satisfy it.

## Review the 1000 AD branches

With the same English data and null build, the [branch replays](native/ct/tests/present.py) drive a new game from the title for each detour. The tests do not edit the save or substitute a destination. To repeat just one path, add a flag such as `--branch castle` or `--branch lab-west`.

```sh
python3 native/ct/tests/present.py "$PWD/build/null/ct" --jobs 3
cc -std=c11 -Wall -Wextra -Werror -Inative/ct/src native/ct/tests/present.c native/ct/src/video/present.c -o build/check-present
build/check-present
cc -std=c11 -Wall -Wextra -Werror -Inative/ct/src native/ct/tests/interior.c native/ct/src/video/interior.c -lm -o build/check-interior
build/check-interior
```

With `CT_TRUCE_TRACE=1`, the renderer logs measured wall spans, supporting columns, pane and fitting counts, and each visible opening overworld frame. The replays also set `CT_TRUCE_ROADS=1` to sample the real walking grid and active exits when control returns to the party. The test explores the reachable region and checks its destinations against the route list. The [review record](docs/ct/scene-reviews.md#1000-ad-before-the-first-gate) identifies the story barrier at the castle and the cases that still need visual review.

The [measurement rules](native/ct/src/video/present.c) operate on live 8-dot cells. The [field renderer](native/ct/src/video/fair.c) reads the actual ground at the centre of each sample and checks both backgrounds. The camera, brightness, and party position never determine the height of a wall. Matching tile runs identify furniture and lights. Matching awning pairs place the stalls in both fair squares. The [tent detector](docs/ct/renderer-experiments.md) checks both layers and closed support columns before placing the seven large tents across the fair and Gato’s clearing. The existing hand-built house models take their beam height from the measurement with clearance for the original windows.

## Check the models without cartridges

With the engine checked out as in the Linux instructions, run the recording renderer from the repository root. It checks mesh sizes, material coordinates, placement on all eight field maps and reuse across scene changes. A synthetic field checks that every drawn face has a texture and that a palette change reaches the window on the next frame. The test compares the kitchen and bedroom prints with their original map regions. It also checks the stair recess, worktop heights, clear exit and space for actor shadows.

```sh
cc -std=c11 -Ibuild/nativeshvc/include -Inative/ct/src native/ct/tests/village.c native/ct/src/video/village.c native/ct/src/video/village_art.c native/ct/src/video/house.c -lm -o build/check-models
build/check-models
cc -std=c11 -Inative/ct/src native/ct/tests/guardia.c native/ct/src/video/guardia.c -lm -o build/check-guardia
build/check-guardia
```

The second test needs only a C compiler and the math library. It checks the 600 AD fields, including the bridge, ladder slopes, trees, stair runs and furniture. It also checks that every cutout fits in the texture atlas with space for the focus filter, the pot meets the tabletop, the crossing is level and the paving between the sanctuary rugs is continuous.

On Linux, this input test checks independent button remapping, taps, held buttons and disconnected controllers. It uses no game data.

```sh
cc -std=c11 -ffunction-sections -fdata-sections -Ibuild/nativeshvc/include -Inative/ct/src native/ct/tests/view_controls.c native/ct/src/input/controls.c -Wl,--gc-sections -o build/check-view
build/check-view
```

## Where the textures come from

The game reads the active map from your local conversion. Each frame, [village_art.c](native/ct/src/video/village_art.c) samples the two field layers before the renderer covers any painted objects. It uses the current palette, tile flips and animation. The source tree stores only the sampling coordinates and mesh definitions. You can use an existing conversion without running the converter again.

[The market recognizer](native/ct/src/video/market.h) checks both awning columns and the paired counter rail. Each stall gets the goods printed between those edges. The cart uses the wheel row and boards beneath both pots to distinguish it from loose stock. The same rules populate the [fitting inventory](docs/ct/fittings.csv).

The signs and shop displays fit complete faces. The quilt curves around the mattress, and the open book spans two sloping pages. Tent panels share coordinates across their seams, so a star can span several triangles. Where the flat painting has no side or back, the model reuses a nearby section of the same material. The dining table keeps the painted dish. Boards continue under the raised plant, and the rug's weave continues under the table.

The lighting adds warm highlights, cool shadows and soft focus near the edges. **H** switches to the original flat game view. For comparison, revision `f2a2747` used the same field artwork on the earlier house models.

## Inside Crono's house

To compare the same recording, run normally for the generated room, use `CT_TRUCE_REFERENCE=1` for the previous renderer or set `CT_TRUCE_ORIGINAL=1` for the English game view. **H** still switches between the enhanced and original presentations. The previous renderer uses [house.c](native/ct/src/video/house.c) for both floors and the measured renderer in other residential rooms.

[interior.c](native/ct/src/video/interior.c) reads the two live 16-dot layers inside the scroll rectangle. It has no location numbers. It groups complete runs into fittings and wall courses, uses [the survey](native/ct/src/video/present.c) for the ceiling and checks clearance for window frames. It shares [the woodworking shapes](native/ct/src/video/joinery.h) with the reference. Shared recipes specify the shape of a turned leg or the height of a counter. The game supplies the evidence for its location, orientation and print. Geometry and lighting remain interpretations.

The cache key includes the tileset, both tile grids, rectangle dimensions, measured span and connected ground levels at the four cell centres of each tile. A script change or a restored map with different tiles rebuilds it. Every frame the renderer reads the current source pixels, backing, palette and curtain brightness. The [interior shader](native/ct/shaders/interior.shade) tests the generated height map along the light direction, then adds local lighting and contact shadows. Eligible figures use the same camera and depth buffer as the furniture. Dialogue, effects, collision and story timing stay with the game.

Set `CT_TRUCE_TRACE=1` to see the `fixture` records in room-local dots and the `interior` summary on entry. The kind number is the index in [RoomKind](native/ct/src/video/interior.h). `survey` gives the supported span and the final cap. A field with only a survey can be on the previous renderer. For a connected staircase, `gallery` gives the joint, edge of the landing, measured rise and horizontal run. The Truce Inn recording checks that the same stair survives the door change. Unresolved multi-storey halls keep the measured renderer. See [the benchmark checks](FIDELITY.md#residential-benchmark) and [the review](docs/ct/scene-reviews.md#connected-floors-and-window-clearance).

The [opening inventory](docs/ct/scene-reviews.md#opening-inventory-and-replay-evidence) includes the western stall route, the eastern side of Porre manor and the extra views at both Fair squares. The [room and fair review](docs/ct/scene-reviews.md#connected-furniture-and-fair-scenery) lists the evidence for each new rule. Watch for both counter ends, a shelf with a missing base row and a wall crossing a stair opening. Run the synthetic tests first, then replay all 25 branches with the English data. A field's fixture count is a regression check. Use matched frames to judge its placement and its lighting.

### Find other uses of the same pattern

On Linux with the converted file, run the static survey after changing the room or market rules. It calls the same recognizer and ground sampler as the renderer. Compare the candidate lists from both revisions, group by layout and position to see repeated uses, then verify the affected fields in play. The survey emits no graphics. It cannot verify current scroll limits or script changes.

```bash
cc -std=c11 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
    -Inative/ct/src -Ibuild/nativeshvc/include native/ct/tests/room_survey.c \
    native/ct/src/video/interior.c native/ct/src/field/walk_ground.c \
    native/ct/src/data/{data,field_places_tables,field_numbers_tables,sound_tables}.c \
    -Wl,--gc-sections -lm -o build/room-survey
build/room-survey build/linux/game.dat >build/room-survey.csv
```

## From the Gate to the Queen’s room

Follow [the scene rubric](FIDELITY.md) when extending this route. The revised downstairs is the visual reference. Preserve the walking space, doorways, tile art, lighting cues and sprite priority of each new place.

[guardia.c](native/ct/src/video/guardia.c) defines the ground under the party and the surface of the surrounding terrain. [fair.c](native/ct/src/video/fair.c) samples the terrain every four map dots and projects the triangles and the party’s feet through the same lens. Tree crowns and cliff edges still use the continuous surface.

- In Truce Canyon the wooden bridge sags between its banks and the stream sits below the planks. The two ladder slopes connect the ledges. The medieval overworld uses its own tiles and mist. The present-day cottages stay in 1000 AD.
- Guardia Forest has overlapping tree crowns and moving patches of light. In the castle, the throne steps rise under the party, and the camera isolates the current stair landing. Light falls from the two windows over the bed on both visits.
- The Cathedral uses the original organ, pews, carpet, switch and chest artwork. [fair.shade](native/ct/shaders/fair.shade) projects light from stained glass and candle brackets. It replaces the fixed shafts of light on the third layer while retaining dialogue. The gallery, organ room, passage and sanctuary lead back to the castle events.

### Layered interiors

Maps 120, 122, 129 through 132 and 198 also draw independent pieces. Each entry in `guardia_parts` specifies a rectangle in map dots and a fold where the top meets the front. A rail spans the two ends of its run. A vertical face has constant world depth. The viewing angle is fixed and only the visible faces have artwork.

1. Read the current cells of both backgrounds, including flips, palette and priority. Extract opaque dots into a temporary texture atlas. Preserve the native sprite priority bands. The tablecloth comes from the lower background, the pot from the upper one. The altar combines both.
2. Reveal the lower layer or continue a nearby floor tile beneath a lifted object. Leave open lanes of retracted spikes in the floor according to the live ground flags. The game controls doors, switches, chests and character movement.
3. Project the pieces, light them in map coordinates and cast shadows on the supporting surfaces. The crossing receives the party’s shadows above the lower stone floor. The focus effect softens distant scenery and gently blends neighbouring colours in a separate display palette for distant townspeople. Party sprites and dialogue keep their original colours.

The [ground and priority readings](docs/ct/scene-reviews.md#where-the-height-comes-from) explain what the field supplies. The renderer identifies solid wall tops from the visible tileset cells and palette indices. The tops share one height around the room, including foreground partitions. A dark arch can have the same backing cell, so foreground art matters. The purple Cathedral chests use the current tile to select a curved cover or an open lid. Both use the same interaction square. The final crossing and its side panels share the landing height through the rail joint.

When adding a piece, check both backgrounds in the open and closed states. Run the geometry test after changing the atlas layout. An unsupported frame or an atlas allocation failure falls back to the native view. All of these changes are confined to drawing.

## Rendering

- The camera projects the world grid and the party's feet through the same lens. The engine draws a shared cottage mesh with two roof colours at 15 sites. The cottage walls, both roof colours and the small trees near Truce sample the live world map. The live world tiles supply the coastline, moving palette and relief elsewhere.
- The fair uses live runs for the striped stalls, wooden benches, fence posts, fountain, bell arch and dance tables. Complete posts get a trunk and cap. Partial runs stay on the original layer. Each table keeps its own dishes. The bell remains a game actor and its two supports expose the original lawn. The two squares reserve the third layer's window rows for text.
- Both Telepod domes and the foliage behind them use the original background priorities. The game places the Gate sprites behind those backgrounds and reveals them through a circular window. Effects at sprite priorities 0 and 1 retain their screen coordinates so they stay aligned with the window.
- Actors retain their original pixel art. In generated rooms and at the fair, eligible figures share the depth buffer with the models. On painted fields, the game still decides which parts of each figure appear behind the upper layer. The camera follows the game and has no free rotation. For placement and material definitions see [village.c](native/ct/src/video/village.c) and [village.shade](native/ct/shaders/village.shade).
- The fair side areas include Gato's arena, the dance area and the Tent of Horrors. Menus, battle effects, the flashback, incompatible screen effects and locations outside this route, including optional village interiors in 600 AD, retain the original renderer. The game continues after Marle rejoins. Movement, event scripts, collision, saves and audio use the upstream systems.

The branch builds with [NativeSHVC 6.44.0](https://github.com/jeff-strutb/nativeshvc/tree/beb4c571e256dd5b59a7cddc3982976b5610b665). The packaged Mac build includes its notice, AGPL-3.0 licence and links to the corresponding source. See [the upstream port](https://github.com/jeff-strutb/chronotrigger) for the rights and licence information for the game and tools.
