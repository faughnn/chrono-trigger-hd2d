# Chrono Trigger HD-2D

Forked from the [Chrono Trigger decompilation and native port](https://github.com/jeff-strutb/chronotrigger) by Jeffrey Wilbur of Strut B, LLC.

**Want to playtest or contribute?** [Join our Discord](https://discord.gg/NcyckSJVGc).

We're rebuilding the world of *Chrono Trigger* in 3D while keeping the original pixel art, character sprites and gameplay. This fork adds a second renderer to the native port. Click the **right stick (R3)** on Steam Deck or press **H** on a keyboard to switch between the original game and the enhanced view at the same moment.

[Play on Mac](TRUCE.md#play-on-mac) · [Build on Linux](TRUCE.md#build-on-linux) · [Explore the atlas](docs/ct/scene-catalog.md) · [View scene scores](docs/ct/scenes.csv)

<p align="center">
  <img src="docs/ct/atlas-fair.png" width="650" alt="The Millennial Fair with the original game on the left and the enhanced view on the right">
  <br>
  <em>The Millennial Fair in 1000 AD. The atlas lets you slide between both views.</em>
</p>

## How far can I play?

The enhanced story route runs from waking up at Crono's house through **Marle's return in 600 AD** after the Cathedral rescue. The renderer falls back to the original view for unsupported scenes.

Our current review covers every known place reachable in **1000 AD before Crono's first time jump**, including optional trips to Porre, the ferry, shops and homes. We're checking each view against a recording of normal play. A location needs at least 90/100, all mandatory checks and no unresolved blockers to pass the [fidelity rubric](FIDELITY.md). Scores remain provisional until review is complete.

## Conversion progress

**Before the First Time Jump** covers the opening and optional detours. **Full Game** includes all 504 indexed maps across every era, including maps we haven't reached in play. The two charts show how much evidence we have for each task. A replay match confirms a model's placement. It still needs a visual check.

Across the **31 opening maps**, the Atlas has labels for 1,132 foreground patterns and support links for all 300 identified objects. All 259 current 3D targets have a replay match. These counts cover the current inventory. New discoveries can change them, and all 31 locations still await final approval.

<p align="center">
  <a href="docs/ct/conversion-progress.png"><img src="docs/ct/conversion-progress.png" width="48%" alt="Before the First Time Jump. Open the full-size chart of artwork, objects, replay evidence and reviews."></a>
  <a href="docs/ct/full-game-progress.png"><img src="docs/ct/full-game-progress.png" width="48%" alt="Full Game. Open the full-size chart of artwork, objects, replay evidence and reviews across all eras."></a>
</p>

[How we count](world/README.md#how-to-read-the-numbers) · [Opening counts](docs/ct/coverage.json) · [Full game counts](docs/ct/full-game-coverage.json)

Share on Discord · [Before the First Time Jump](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/docs/ct/conversion-progress.png) · [Full Game](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/docs/ct/full-game-progress.png)

## Try it locally

Bring your own US and Japanese SNES dumps. The repository contains no ROMs or converted game data.

**Mac** · Install Xcode with the Metal toolchain, Python 3 and Homebrew. From the project directory, run the following and choose both game files when prompted.

```sh
brew install cmake ninja glslang spirv-cross
bash Play-Mac.command
```

**Linux** · Follow the [Vulkan setup and build instructions](TRUCE.md#build-on-linux), then launch `build/linux/ct`.

Use the **arrow keys** to move, **X** to interact, **Z** to run or cancel and **Return** to confirm a name. Start in the original view by setting `CT_TRUCE_ORIGINAL=1` before launch.

## How the conversion works

Crono's house is our reference for converting other rooms automatically. The aim is to improve a shared rule once and test it everywhere the game uses the same artwork.

- **Architecture** · Read both live background layers and measure from the floor to the solid wall top in eight-pixel steps. Account for windows, doors and raised landings. Keep the black space between rooms black.
- **Furniture and scenery** · Match reused tile patterns to build separate models for objects such as chairs, counters and tents. Use the current room's artwork and palette.
- **Characters and light** · Combine the game's sprite priorities with geometry depth and transparent pixels. Use light, shadows and selective focus to give the original art depth while keeping play readable.

[Renderer experiments](docs/ct/renderer-experiments.md) · [Related projects](docs/ct/related-projects.md) · [Route and test guide](TRUCE.md)

## Compare scenes on your phone

The [conversion atlas](docs/ct/scene-catalog.md#visual-atlas-on-a-phone) combines original and enhanced gameplay, map previews and the [Beads checklist](.beads/README.md). Inspect wall heights and sprite layering, or follow a piece of furniture to other rooms that reuse it.

<p align="center">
  <img src="docs/ct/atlas-comparison.png" width="31%" alt="Original and enhanced kitchen gameplay with a draggable divider">
  <img src="docs/ct/atlas-objects.png" width="31%" alt="Furniture boundaries and actor anchors in the original kitchen">
  <img src="docs/ct/atlas-fittings.png" width="31%" alt="Searchable furniture index with source thumbnails and reuse counts">
</p>

### Explore the database

[Download the SQLite Atlas](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/world/atlas.sqlite) to query all 504 maps, tile labels, object placements, supports, reviews and replay evidence without a ROM. The shared file contains no artwork or playable maps. See the [schema and example queries](world/README.md).

To add pictures, run this from a checkout with Python 3 and NumPy. One unmodified US or Japanese ROM, its ZIP or an existing `game.dat` is enough for the Atlas.

```sh
python3 world/local.py "/path/to/Chrono Trigger.sfc"
```

Open `build/local-atlas/atlas.html` on your phone or query `build/local-atlas/world.sqlite`. Both files stay private. The US edition lacks one Japanese ending picture. Omit the path to use an existing local conversion or a dump in `references/`.

### Rebuild gameplay comparisons

After the Linux setup, install NumPy and ImageMagick 7 with WebP support. Generate the comparison images from your own game data.

```sh
python3 native/ct/tools/atlas_build.py build/linux build/atlas
```

For a focused review, add `--pre-gate` to capture the opening and all 25 detours. Add `--previous PATH` for a three-way comparison with a prior build, or `--restore` to compare each capture with a quick reload. The [opening review](docs/ct/scene-reviews.md#opening-inventory-and-replay-evidence) explains how we separated the Fair goods, workshop machinery and residential chests from their surroundings.

Open **Progress** to switch between the two charts. Expand **What still needs work?** to see which objects need another camera angle or a closer look at their geometry. In **Tiles**, search for `brown pot` and tap a crop. **World** shows what holds that pot up, including the one on the counter in Leene Square.

Transfer `build/atlas/phone.html` to your phone and open it offline. Add `--watch` to the build command to refresh comparisons after renderer changes. You can also browse the [feature index](docs/ct/feature-index.csv) and [furniture catalogue](docs/ct/fittings.csv) directly on GitHub.

## Credits and ownership

This fork builds on Jeffrey Wilbur and Strut B, LLC's [Chrono Trigger decompilation and native port](https://github.com/jeff-strutb/chronotrigger) and [NativeSHVC](https://github.com/jeff-strutb/nativeshvc). The [original project documentation](UPSTREAM.md) covers the decompilation, verification, supported platforms and [licensing and ownership](UPSTREAM.md#license-and-ownership).
