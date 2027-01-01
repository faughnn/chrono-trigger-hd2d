# Truce and the Millennial Fair

Start a new game. The enhanced view is on by default for the opening panorama, both floors of Crono's house, the nearby overworld and the Millennial Fair. Press **H** in those locations to switch between views. Leave H unassigned in the button settings. The choice lasts until you quit. Set `CT_TRUCE_ORIGINAL=1` before launch to start in the original view.

Use the arrow keys to walk, **X** to interact and **Z** to cancel or run. Return confirms a name. Escape opens the pause screen.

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

## Test the opening

On Mac use `bash Play-Mac.command --check`. The following Linux commands exercise the same logic and sound without a display. The null renderer submits the scene but produces no pixels. Use the Vulkan or Metal build to check the picture.

```sh
CC=clang cmake -S native/ct -B build/null -G Ninja -DNSHVC_ROOT="$PWD/build/nativeshvc" -DNSHVC_HOST=null -DNSHVC_RENDER=none
cmake --build build/null --target ct
export PORT_RESDIR="$PWD/build/null"
python3 native/ct/tools/mac_audio_check.py "$PWD/build/null/ct"
python3 native/ct/tests/truce.py "$PWD/build/null/ct"
```

The replay uses the original English script and default controls. It starts a new game twice, meets Marle, returns her pendant, visits the lower square, stops at the candy stand, runs the Telepod experiment and follows her through the Gate. It compares map and story changes by update number, checks graphics switches and compares the two stereo mixes byte for byte. It uses temporary save directories. These are offline mixer tests. Check output through the speakers separately.

## Check the models without cartridges

With the engine checked out as in the Linux instructions, run the recording renderer from the repository root. It checks mesh sizes, material coordinates, placement on all eight field maps and reuse across scene changes. A synthetic field checks that every drawn face has a texture and that a palette change reaches the window on the next frame. It also checks the house surface records, light maps and space for actor shadows.

```sh
cc -std=c11 -Ibuild/nativeshvc/include -Inative/ct/src native/ct/tests/village.c native/ct/src/video/village.c native/ct/src/video/village_art.c native/ct/src/video/house.c -lm -o build/check-models
build/check-models
```

## Where the textures come from

The game reads the active map from your local conversion. Each frame, [village_art.c](native/ct/src/video/village_art.c) samples the two field layers before the renderer covers any painted objects. It uses the current palette, tile flips and animation. The source tree stores only the sampling coordinates and mesh definitions. You can use an existing conversion without running the converter again.

The signs and shop displays fit complete faces. The quilt curves around the mattress, and the open book spans two sloping pages. Tent panels share coordinates across their seams, so a star can span several triangles. Wood, paving and foliage repeat at the original pixel scale. Where the flat painting has no side or back, the model reuses a nearby section of the same material. On the kitchen table, complete boards replace the painted place settings under the 3D dishes.

The lighting adds warm highlights, cool shadows and soft focus near the edges. **H** switches to the original flat game view. For comparison, revision `f2a2747` used the same field artwork on the earlier house models.

## Inside Crono's house

[house.c](native/ct/src/video/house.c) builds the upstairs room and the downstairs kitchen and parlour independently. The attic stairs descend below the floor. Downstairs, two roof peaks cover the range and the staircase. The field still owns the original walkable space and the events that move the characters.

The house uses a lower camera angle than the market. The camera turns slightly as the party crosses a room. Both the sprite positions and the light sources use the same projection as the furniture.

At load time the renderer projects the room geometry along the direction of sunlight through the window. It also measures the height of the furnishings above the floor. [house.shade](native/ct/shaders/house.shade) uses these maps for shadows from the window bars and for softer shading under furniture. It reads the live curtain animation to control the morning light. Each frame the renderer adds shadows for moving actors between the surface records and the lighting data.

## Rendering

- The camera projects the world grid and the party's feet through the same lens. The engine draws a shared cottage mesh with two roof colours at 15 sites. The cottage walls, both roof colours and the small trees near Truce sample the live world map. The live world tiles supply the coastline, moving palette and relief elsewhere.
- The fair has striped tents, stalls, a tiered fountain, stone railings, trees, flower beds and lamps. The bell hangs in a new arch and still uses its original animation. The two squares draw their own shadows and reserve the third layer's window rows for text. The Telepod machines, many paths and other details keep their original art.
- The actors remain sprites. Changing the view changes how their feet reach the screen. The camera follows the game and has no free rotation. For placement and material definitions see [village.c](native/ct/src/video/village.c) and [village.shade](native/ct/shaders/village.shade).
- The side areas include Gato's arena, the dance area and the Tent of Horrors. Menus, battles, incompatible screen effects and locations outside this slice use the original renderer. The game continues after the Gate. Movement, event scripts, collision, saves and audio use the upstream systems.

The branch builds with [NativeSHVC 6.44.0](https://github.com/jeff-strutb/nativeshvc/tree/beb4c571e256dd5b59a7cddc3982976b5610b665). The packaged Mac build includes its notice, AGPL-3.0 licence and links to the corresponding source. See [the upstream port](https://github.com/jeff-strutb/chronotrigger) for the rights and licence information for the game and tools.
