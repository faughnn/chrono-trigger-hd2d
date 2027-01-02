# World database

[Download the public SQLite index](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/world/atlas.sqlite) or open `world/atlas.sqlite` from a checkout. It contains the [Conversion Atlas](../docs/ct/scene-catalog.md) metadata, including tile IDs and signatures, counts by map, object positions, support links, review scores and replay observations. No ROM or game build is needed for [SQL queries](#example-queries).

| File | Contents | Where it belongs |
| --- | --- | --- |
| [atlas.sqlite](atlas.sqlite) | [Shared schema](schema.sql) and reviewed or derived records, including the coordinates to illustrate each sample | Git |
| `build/local-atlas/world.sqlite` | Same index extended with [private tables](private.sql) for tile images, sample crops, full map grids and ground shapes | Local only |
| `build/local-atlas/atlas.html` | Offline viewer with embedded map, fitting and tile images | Local devices only |

## Add artwork from one cartridge

Run from the repository root with Python 3 and NumPy. Use an unmodified, headerless 4 MiB US or Japanese dump (`.sfc`, `.smc` or ZIP) or an existing `game.dat`. The Atlas needs no emulator, native build or network connection.

```sh
python3 world/local.py "/path/to/Chrono Trigger.sfc"
```

With no argument, the command looks for `native/ct/assets/game.dat`, then `build/linux/game.dat`, then supported files in `references/`. It verifies the cartridge and decodes the map data in memory. An existing conversion must match the published map data. The command reads the shared database in read-only mode, checks the reconstructed tiles and placements, and builds the two private files in a temporary directory before replacing previous outputs. Rerun after pulling a new index. Use `--output build/another-directory` to keep multiple copies.

The Japanese edition and the combined conversion supply all 10,873 foreground images and 1,500 context crops. The US edition supplies 10,767 and all 1,500 crops. It lacks the M088 ending picture. The US copy keeps the shared metadata for that map, leaving its 106 tile images and two grid layers absent. When both dumps are found, the tool uses the Japanese one for the Atlas.

Transfer just `build/local-atlas/atlas.html` to your phone. The viewer uses PNG, or smaller WebP previews when ImageMagick 7 is available. The static map and furniture previews come from the cartridge. Replay observations come from the published index. For original and enhanced **gameplay screenshots**, use the [full capture workflow](../docs/ct/scene-catalog.md#visual-atlas-on-a-phone).

To make a text-only viewer with the same search and progress tabs, run the following with standard Python.

```sh
mkdir -p build
python3 native/ct/tools/scene_catalog.py --check --world world/atlas.sqlite --html build/public-atlas.html
```

## Editing the catalogue

The [pattern scanner](discovery.py), [coverage calculations](metrics.py) and [viewer export](export.py) use the [Chrono Trigger adapter](chrono/source.py). Object and replay rules live in [chrono/rules.py](chrono/rules.py).

Beads owns the review checklist. Write individual classifications in [tiles.json](chrono/tiles.json), groups of reviewed pieces in [tile_families.json](chrono/tile_families.json) and family, location and review declarations in [catalog.json](chrono/catalog.json). Each group enumerates exact IDs in one tileset and records its visual evidence. Duplicate membership, missing evidence and groups declaring standalone objects fail the build. Only an individual entry can nominate a single tile as an object. The database is disposable. Editing it directly loses changes on the next build. The game loop never opens SQLite.

## Rebuild the index from source

Run from the repository root with Python 3, NumPy and an existing [Linux conversion](../TRUCE.md#build-on-linux). To recalculate the records without replay observations, run the following.

```sh
python3 world/build.py build/linux/game.dat build/survey
python3 native/ct/tools/scene_catalog.py --check --world build/survey/world.sqlite --html build/survey/atlas.html
```

A static build has no replay matches. For evidence from gameplay, use the normal [visual Atlas](../docs/ct/scene-catalog.md#visual-atlas-on-a-phone) with ImageMagick 7. The following command also tests quick reloads.

```sh
python3 native/ct/tools/atlas_build.py build/linux build/atlas --pre-gate --restore
```

The build produces `world.sqlite`, `phone.html`, `offline.html` and a private media library. The `--pre-gate` switch selects recordings for Before the First Time Jump. Every build still indexes the whole game's map records. The browser reads an embedded summary and works offline. A change to the inventory, schema or rules requires a rebuild.

## How to read the numbers

Each fraction describes a different population. The scope selector switches between **Before the First Time Jump** and **Full Game**. The latter includes records with no confirmed play route. Choose **World** for one map. A child view shares the parent map's inventory. The same object appearing in several captures earns credit once.

| Measure | Numerator | Denominator |
| --- | --- | --- |
| Foreground tiles labelled | Explicitly named tileset and tile ID pairs | Distinct foreground pairs with decoded ink inside initial field windows |
| Object candidates identified | Named fitting sites, including inferred families | Named sites plus uncovered sites from the unnamed repeat scan |
| Objects linked to a support | Named sites with a floor, wall or parent edge, including inferences | Named fitting sites |
| 3D targets matched in replays | Matching model placements intersecting the native view in at least one lit capture | Named fitting sites eligible for separate geometry. Light-only brackets and flat mats are excluded |
| 3D targets with reviewed rules | Replay matches with a checked view and explicit object, revision, route and update evidence | Same 3D targets |
| Named views visually checked | Child views with an explicit positive visual check | Tracked child views, excluding explicit exclusions |
| Locations fully approved | Closed map reviews meeting the [rubric](../FIDELITY.md) | Tracked fields and worlds in scope, excluding explicit exclusions |

A zero denominator displays as N/A. A missing capture earns no model credit. The image also reports the remaining unnamed sites and unlabelled foreground patterns. Discovered sites include possible scenery fragments. Single-use art, moving layers and scripted states can still hide additional objects. Growing the inventory can lower a percentage. These fractions do not estimate the percentage of the game completed.

The replay header counts distinct parent maps with a lit capture. This includes original-only frames. **What still needs work?** groups missing supports and unmatched targets by family. For each unmatched target we test its source rectangle against every recorded 256 by 224 camera window in enhanced room or field mode. The results distinguish no eligible capture, always outside the window, and at least one overlap. An overlap can still be occluded. It earns no credit on its own.

Aim to resolve each candidate with evidence. Start with repeated patterns and check for fragments, scenery and shared artwork before creating objects. Review supports against neighbouring footprints, record uncertainty, then extend normal play routes for missing angles. Test geometry in already sampled windows. For foreground labels, work on reusable families first. A decorative tile can have a label without becoming a 3D target.

The scanner runs independently for the two scopes. A partner that always touches a tile in 1000 AD might be absent later. A placement repeated on the same layout under another script is one physical site, keyed by tileset, layout, source rectangle and family. Any supporting replay in the selected scope counts for that site. Each map's own evidence stays separate. The numbers across maps therefore need not add up to the overall figure.

### Reconcile a repeat scan

Keep the previous database in a separate directory. After rebuilding, compare every previously flagged position, including positions now covered by a larger fitting. Both builds must use the same converted data.

```sh
python3 world/reconcile.py build/previous/world.sqlite build/atlas/world.sqlite > build/repeats.csv
```

The report deduplicates shared sites and includes an example map, label, evidence and any overlapping families. Check empty labels first. Overlap alone cannot prove that a tile is part of a model. Use `--scope All` to compare full game scans. The [opening review](../docs/ct/scene-reviews.md#opening-inventory-and-replay-evidence) shows the results for the first 41 patterns.

## Data model

- **Native sources.** `planes` stores the dimensions of each layout layer. Private `cells` holds its grid. `layers` assigns a tileset to each map layer. `tile_occurrences` joins them. F sets are field art, O sets are field overlays and W sets identify an overworld definition and layer. `tile_usage` distinguishes full layouts and known starting windows. A null window count means that alignment is uncertain. Ground shapes and both levels are stored in `ground_types`. Floor numbers and priority bits cannot establish a physical height.
- **Scenes.** `scenes` covers the entire Beads catalogue. `maps` covers 496 field records and eight worlds. Views reference a parent. `travel` contains potential destinations from exits and scripts. `checkpoints` records planned moments and `captures` records each replayed view with its scroll, brightness and mode. Location and era stay empty where we lack an assignment. The flat map index can still find those records.
- **Objects.** `object_types` gives each family a category, proposed main material, target and possible light source. `object_variants` groups shared front artwork by family and source detector. Each `instances` row retains the two-layer pattern and map. `relationships` connects it to a support on that map. Cross-map links and cycles fail validation. Uncertain links remain absent. The `objects` view joins this evidence for readers.
- **Review.** `observations` distinguishes inferred, authored, native, recognized and verified findings. `model_evidence` records the matched updates. A room match requires the correct family and exact source rectangle after undoing scroll. The Fair probe checks actual instance origins. Authored parts require a visible cut with the same family and bounds. Other model families need equivalent probes before they earn credit. `reviews` stores the Beads scores and six checks. `coverage` stores integer fractions.
- **Private media.** The shared `sample_sites` table lists example coordinates. Local `artwork` uses one palette per foreground pattern, preferring the active review. `samples` shows labelled and suggested opening tiles in their surroundings. For the repeat test the index retains every qualifying context even after a larger fitting covers a site. Other labelled patterns have one representative crop. The static crops have no sprites, live script edits or overlay effects. Field records with no tileset and effects retaining earlier banks have no invented artwork. World weather overlays are outside this first survey.

### Example queries

These queries work against either database. Find every use of a Fair pot and its support.

```sql
SELECT scene, site, anchor, parent, support_basis, modeled, verified
FROM objects
WHERE family = 'pot' AND origin = 'tile-label'
ORDER BY scene, y, x;
```

Find unexplained sites and the scenes that would benefit from a new rule.

```sql
SELECT tileset, tile, count(DISTINCT site) AS sites, group_concat(DISTINCT scene) AS maps
FROM leads WHERE scope = 'Pre-Gate'
GROUP BY tileset, tile ORDER BY sites DESC;
```

## Adding evidence

1. Inspect both layers, ground and nearest neighbours. The repeat scan requires a partially transparent foreground, fully blocked ground, at least two aligned backgrounds and two independent sites outside larger fittings. Doors, ladders, animated tiles and fixed pairs stay available through the other filters. A joined pair must touch in the same direction at every site and share a map window. Foliage edges can still pass.
2. Add a label keyed by set and tile ID with its evidence. Only add an `object` family when the whole object fits the tile. Register a new family with its own fitting Bead, taxonomy and feature checks. Follow the [inventory refresh](../docs/ct/scene-catalog.md#reproduce-the-inventory) to update the checklist. A single ID can represent different artwork in another tileset.
3. For multi-tile objects, extend the shared geometry detector with positive examples and partial-pattern rejections. Compare the new instances in motion. Keep a proposed material or inferred support separate from a measured property.
4. Record the view check on the Bead. A reviewed rule also needs a matching entry in `chrono/catalog.json` with its exact site, revision, route and update. Reopen reviews when the supporting evidence changes. Build the Atlas again.

## Publishing the shared index and progress images

Install Pillow and the DejaVu Sans, Sans Mono and Serif fonts for chart generation. Add `--publish-progress` to an Atlas build, or regenerate from a complete, current set of matched replay frames.

```sh
python3 world/build.py build/linux/game.dat build/atlas --frames build/atlas/replay/frames.json --publish
python3 world/progress.py --check
```

A complete recording plan refreshes both reports and `world/atlas.sqlite`. The [publisher](shared.py) creates an empty file from the public schema and inserts only the listed tables in primary key order. It checks the schema, foreign keys, integrity, unused pages, binary values and common embedded image signatures. The repository pre-commit hook repeats the checks on the staged index. A run with `--pre-gate` refreshes only the opening report, leaving the shared database and full game report intact. Other partial plans cannot publish. The charts contain aggregate counts and original artwork drawn by the script. The build sends no messages.

| Scope | Stable image for Discord | Counts for a bot |
| --- | --- | --- |
| Before the First Time Jump | [PNG](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/docs/ct/conversion-progress.png) | [JSON](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/docs/ct/coverage.json) |
| Full Game | [PNG](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/docs/ct/full-game-progress.png) | [JSON](https://raw.githubusercontent.com/faughnn/chrono-trigger-hd2d/main/docs/ct/full-game-coverage.json) |

Use `title` for display. The original `scope` keys (`Pre-Gate` and `All`) stay stable for queries and integrations. Each pair under `counts` gives the numerator and denominator. For the replay header use `sampled_maps` and the denominator of `approved`. Run `python3 world/progress.py` to redraw both images from a clean clone. Byte comparisons require the same fonts and Pillow environment.

Commit only `world/atlas.sqlite` as a database. Keep illustrated databases, thumbnails, HTML, recordings, saves and converted game data private under `build/`.

## Verification

```sh
python3 world/test_shared.py
ATLAS_LOCAL=build/local-atlas/world.sqlite ATLAS_REFERENCE=build/atlas/world.sqlite python3 world/test_shared.py
python3 world/test_world.py
WORLD_DB=build/atlas/world.sqlite python3 world/test_world.py
python3 native/ct/tests/scene_catalog_test.py
python3 native/ct/tests/atlas_test.py
python3 native/ct/tests/atlas_browser.py build/atlas/phone.html
```

The first check runs without a ROM. The second compares a restored copy with a complete local build, including the image bytes. Add `ATLAS_VERSION=us` when testing a US-only restore.
