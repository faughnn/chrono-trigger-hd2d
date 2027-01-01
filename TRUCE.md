# Truce on macOS

This branch builds the native Chrono Trigger port with an optional 3D terrain renderer for the area around Truce. The game starts in the original graphics mode. In 1000 AD, walk out of Crono’s house and press **H** on the world map. Press **H** again to switch back. Leave H unassigned in the button settings. The choice lasts until you quit.

Use the arrow keys to walk, X to interact and Z to cancel or run. Return confirms a name. Escape opens the pause screen.

## Run a prebuilt app

Download the universal build from the latest green **Truce macOS** run for this branch. Unzip the Actions archive, then unzip **Truce-Mac.zip**. Put your converted **game.dat** next to **Truce.app** or choose it when prompted. Keep that data private. No ROMs, converted data, saves or audio recordings are in the build. The app is ad hoc signed for local testing and has no Apple notarisation. The build targets Intel and Apple silicon on macOS 13 or later with Metal.

## Build from a checkout

Install Xcode with the Metal toolchain, Python 3 and the build tools. If Homebrew is installed, run the following from the root of this branch.

```sh
brew install cmake ninja glslang spirv-cross
bash Play-Mac.command
```

The launcher fetches the pinned NativeSHVC revision into the ignored build directory. Choose your original US and Japanese .sfc files or their ZIP archives when prompted. The converter checks the two dumps before use. You can also put them in the ignored references directory before starting. The first conversion can take several minutes. This local build includes your private data in build/mac/ct.app. Do not share that bundle. The data-free CI build uses `bash Play-Mac.command --compile-only` from a clean checkout.

## Test

```sh
bash Play-Mac.command --check
```

This checks for signal on both stereo channels, then replays a new English-language game twice through the house and out to the fair. It checks the three renderer switches and compares output audio byte for byte. It uses temporary save directories. These are offline mixer tests. Check output through the speakers separately.

## Scope

The 3D grid, dynamic colour palette, shadows, coast and water are derived from live world data. The renderer uses the original sprite animation, priority and common sprite anchors. Elevation is inferred from tile groups and colours. Buildings are relief on the grid, with no individual building models. Other locations, interiors, flight, scripted sequences, menus and the fair use the existing renderer. There are no changes to story scripts, collision, movement, saves or the sound driver.

The branch builds with [NativeSHVC 6.44.0](https://github.com/jeff-strutb/nativeshvc/tree/beb4c571e256dd5b59a7cddc3982976b5610b665). The combined build includes its notice, AGPL-3.0 licence and links to the corresponding source. The upstream game port retains its own licence.
