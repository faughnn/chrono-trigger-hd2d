# Conversion atlas

Use [Beads](../../.beads/README.md) to record work. The three tables are read-only views of the same issues.

| Index | What to look up |
| --- | --- |
| [Scenes](scenes.csv) | Stable scene key, Bead, scope, status, score breakdown, checks, evidence, remaining work, features and technical facts |
| [Feature index](feature-index.csv) | A feature or technique, the relevant checks, pre-Gate subset and all matching scene and issue IDs |
| [Fittings](fittings.csv) | Each placement, family task, field task, layout coordinates, shared front and exact two-layer matches |

To create a searchable, text-only phone view of the tracked snapshot, run the following from the root. No game files or database are needed.

```sh
mkdir -p build
python3 native/ct/tools/scene_catalog.py --check --html build/atlas.html
```

Open the file and select a scene to see its scorecard and links to matching records. **Opening** shows the current milestone, **Before the First Time Jump**. **All scenes** includes future work. **Fittings** groups by family. Select a front or both layers to follow a match. Search by map number, name, Bead, `layout-60`, `tileset-2` or `feat-chair`.

## World database

The [shared SQLite database](../../world/atlas.sqlite) links scenes to tile labels, object supports and matched replay evidence. Add `--world world/atlas.sqlite` to the text export above for **World**, **Tiles** and **Progress** without any game files.

For an illustrated copy, run `python3 world/local.py "/path/to/Chrono Trigger.sfc"` with NumPy. Open `build/local-atlas/atlas.html` on your phone. The [local import guide](../../world/README.md#add-artwork-from-one-cartridge) covers ZIP files, US and Japanese differences and existing conversions. The shared file stays unchanged. Use the full visual build below for gameplay comparisons.

Use **Progress** to switch between **Before the First Time Jump** and **Full Game**. Expand **What still needs work?** for groups of unnamed patterns, missing supports and unmatched 3D targets. Use **World** to inspect support links and travel references, or choose **Coverage and supports** on a scene. **Tiles** covers initial field foregrounds. **Repeat scan** shows candidates even when they have since received names. **Unnamed leads** lists the patterns awaiting a label, starting with those that explain the most uncovered sites. Select **Single site** for unrepeated art. Tile coordinates in the crops are in 16-dot units. Fitting coordinates are in source pixels.

## Review after a renderer change

Start with the **Opening** list and choose a technique in **Filters**. The [experiment results](renderer-experiments.md) explain the evidence. Each filter includes candidates for testing. Membership alone never establishes that an effect is visible or a location passes.

| Technique | First comparison | What to check elsewhere |
| --- | --- | --- |
| `depth-order` | Crono under the blanket (M002), then the Fair cart (M005) | Check pixel gaps, native priority and each actor’s identity. Compare opposite sides and movement. |
| `live-print` | Stalls on both Fair squares and the balloon cart (V005.5) | Compare each display to the native goods under its own awning. Walk behind the pots and back in front of the wheels. |
| `roof-support` | Fair squares M005 and M439, Gato M006 | Check roof seams, lining and supports. The Telepod machines must stay visible. |
| `scroll-height` | Truce Inn stairs V012.2 | Compare the same map points as the camera scrolls. Check both levels of a crossing. |
| `visible-layers` | Truce on foot V496.2 and ferry V496.3 | Include fades and scripted travel without walking control. Check return trips and the first Gate separately. |
| `wall-span` | Truce Market M017 and Porre Inn M055 | Check window clearance and gallery rise above the measured floor. Inspect the black edge on every side. |

For a public playtest report, record the GitHub issue link on the matching Bead after triage. Keep the scene score and sign-off in Beads. If the defect concerns reused art, use the fittings index to identify other sites before closing the report.

## Visual atlas on a phone

Follow the [Linux Vulkan build](../../TRUCE.md) once with your own dumps, the pinned NativeSHVC revision and Ninja. Install NumPy for Python 3 and ImageMagick 7 with WebP support. A headless Vulkan device such as Mesa lavapipe works. Run from the repository root.

```sh
python3 native/ct/tools/atlas_build.py build/linux build/atlas
```

This checks the Beads export and map metadata, rebuilds the executable and a separate instrumented test binary, runs the controller recordings, matches the states and regenerates the images and pages. Add `--watch` to repeat after changes to renderer sources, shaders, recordings, atlas tools, the plan, Beads snapshot or converted data. Run the existing fitting refresh below when the recognizer changes. The watcher does not edit issues or award points.

| Output in `build/atlas/` | Use |
| --- | --- |
| `world.sqlite` | Private relational index used to generate the three extra tabs. Keep this database local. |
| `phone.html` | Transfer just this file. Open it in a browser with JavaScript and WebP support. All assets are embedded. Comparisons are 480 × 360. Supplying a baseline also enables **Previous** here. |
| `offline.html` | Full 800 × 600 frames, plus previous-build comparisons when supplied. |
| `index.html` and `media/` | Serve together on a private HTTP origin. This version fetches thumbnails as they approach the screen and comparison images when the scene opens. Keep the replay directory private. |
| `replay/` | Input text, route traces, lossless frame files, inspection planes and the verified frame list. Keep these out of Git. |

If your attachment viewer blocks scripts, open the saved HTML in a browser. For an optional vertical PDF of the gameplay captures, install ReportLab and run `python3 native/ct/tools/atlas_print.py build/atlas build/atlas/comparisons.pdf`. Add `--pre-gate` to print only the 1000 AD review. Each page includes the previous build when available.

**Using the atlas.** Open a location and select a moment. Drag the divider or use the arrow keys. Tap **Original** or **HD-2D** for a complete frame. **Previous** compares the baseline against the current build. **Filters** can limit the results to comparisons, base maps or missing images. The original review and feature filters still apply. The **Fittings** tab shows lossless crops. Use **Front** to follow a shared foreground across different backings and **Both layers** for a stricter match.

**Coverage.** A controller capture can appear under its field and a named child view. Count the capture once. **Base map** means a static preview of the first two layers from the initial map rectangle and palette. Moving sprites, effects, scripts, layer three, live scroll changes and prior contents of reused tile banks can change the result in play. Empty or unsupported records stay unillustrated. A fitting crop includes the source background inside its bounds. A shared crop does not prove that the objects behave identically.

### Inspecting the data

Diagnostics use the 256 × 224 original space, before the enhanced camera projects the scene.

- **Walls** shows the solid cap mask. Measured spans use 8-dot cells. The rendered cap may need clearance above that measurement.
- **Height** shows the renderer's support surface in generated rooms and sampled terrain elsewhere, including detected wall caps. The scale is local to the frame. It is an inference, independent of collision and the game's storey numbers.
- **Layers** colours the winning opaque BG1 or BG2 pixel by its low or high priority, after scroll and tile flips. This excludes actors, dialogue, window masks, colour math and additional backgrounds.
- **Objects** shows live room or authored part bounds, unmatched static candidates as dashed rectangles, and field actor anchors. Counts refer to detected items in view. No box does not establish that a space is empty. The world renderer supplies terrain without field actor anchors.

### Reproducing comparisons

Use `--pre-gate` on `atlas_build.py` to limit the recordings to the active Beads scope. The opening review covers 59 updates on 26 recordings, including the opening. The cart has three comparisons under V005.5. M056 covers arrival by ferry and on foot. The other 24 captures on the medieval route stay separate.

The [capture plan](../../native/ct/tests/atlas_views.json) maps a controller route and update to the expected field, scene key and title. Extend it with a reachable update from [present.py](../../native/ct/tests/present.py) or [truce.py](../../native/ct/tests/truce.py). Use `--plan FILE` for a smaller set, or `--jobs 1` for a low-memory machine. To compare three builds, configure a second, compatible Linux Vulkan build with the same NativeSHVC and local game data at the baseline revision. For example, with `f857050` configured under `build/baseline`, run the following.

```sh
python3 native/ct/tools/atlas_build.py build/linux build/atlas --previous build/baseline
```

Add `--restore` to the build or capture command to replay each route with a quick save and load immediately before every selected update. The test uses private save directories and requires the same route trace, actor coordinates, geometry, full image and inspection plane as uninterrupted play. A single reload check does not exercise a later return through the in-game save menu.

The test loop runs every game update and submits draws only at selected moments. It never writes to the original build's executable, dependency source or user saves. It compares the full route trace, frame count, update, field, story, scroll, dialogue step, brightness, layer enables and margins. A mismatch fails the build. Identical images are stored once. The image index reports changed pixel counts at capture resolution before compression. They measure difference, independent of quality. An original-only fallback has no comparison or inferred overlay. These sparse captures cannot qualify fades, input timing, continuous animation or restore behaviour on their own.

Run the contract tests with `python3 native/ct/tests/atlas_test.py`. With Playwright and Chromium available, run `python3 native/ct/tests/atlas_browser.py build/atlas/phone.html` and repeat for `offline.html`. The browser test exercises the kitchen, filters, comparisons, overlays and fitting links at 360, 390 and 1024 CSS pixels.

## What counts as a scene

The index has **602 review records**. This includes possible and non-playable records. Reachability needs a normal controller route. A location can contain multiple views and change during play. Add a child when a new room, scroll window, visit or event state needs separate proof.

| Key | Count | Interpretation |
| --- | ---: | --- |
| M000 to M495 | 496 | Field records, including staging, alternate endings, empty and uncertain slots |
| M496 to M503 | 8 | World records. Their W layout IDs use a separate map table |
| M504 to M510, M511 | 8 | Seven modulo-eight aliases and a reserved arrival value. World exits use 511 to start a script |
| P00 to P15, T0 to T3 | 20 | Sixteen native scene programs and four tunnel forms |
| V | 35 | Individually tracked views, with 23 before the Gate and 12 on the medieval route |
| U, B, C | 35 | Thirteen interface groups, ten overlay or transition checks and twelve optional movie variants. These check compatibility |

The native definitions are in [game.h](../../native/ct/src/system/game.h), [field dispatch](../../native/ct/src/field/main_loop.c), [world loading](../../native/ct/src/world/map_load.c), [scene.h](../../native/ct/src/scene/scene.h) and [tunnel dispatch](../../native/ct/src/field/event_special_scenes.c). Interface and overlay rows group related screens. The [movie variants](../../native/ct/src/movie/movie.h) belong to the port. No optional media is needed to use the tracker.

Names are working labels. They use the [review notes](scene-reviews.md), the native code and the location ID cross-reference in [Temporal Redux](https://github.com/OnemusCT/temporal-redux/blob/4885fa02ef77ad7e56e9b42136de0c2384877917/sourcefiles/editorui/lookups.py). Correct them with evidence as routes are traced. Keep the numeric keys stable. The index covers the record tables and known views. It cannot certify every event combination, every branch, every menu subpage or every prop in an unseen room.

## Review and sign-off

The initial 31 map scores come from [the per-location estimates](scene-reviews.md#per-location-estimates) at `d8a2559`. H and F refer to the house and fair comparison pages. Later view and field records can contain older captures without a current score. Do not copy parent scores to child views.

Update metadata on the Bead. Inspect it with `bd show ID --json`. A typical command for a single verified mark is `bd update ID --set-metadata objects=2.5`. For several fields use `bd update ID --metadata @build/review.json` with a JSON object containing the changed keys. Keep history and reasons for changes in issue notes. Export with `python3 native/ct/tools/scene_catalog.py --export`.

| Metadata | Evidence |
| --- | --- |
| route, revision, evidence, findings | Controller recording or instructions, build ID, comparison and update, deductions and unresolved checks |
| layout, art, structure, objects, light, focus, play | Full, half or zero against maxima of 25, 25, 10, 5, 10, 10 and 15 |
| route_ok, frames_ok | Normal access verified, original/previous/current captures matched at the same state |
| visual_ok, play_ok | Full-size and phone comparison inspected, controls and play checked in both views |
| restore_ok, blocker_free | Save and return checked where supported, no unresolved blocker. Document any inapplicable check in findings |

A blank mark is untested. Partial scores have no total. Explicit false means a check failed. The exporter requires a closed issue, all six checks explicitly true, complete evidence, at least 90/100 and resolved child views for approval. A closed record with an evidence-backed `excluded=true` has no score. Compatibility and alias checks also require evidence for closure. See [FIDELITY.md](../../FIDELITY.md#sign-off) for the actual review tests. Stop a regression from inheriting old approval by reopening the affected Beads and clearing the invalidated marks and checks.

To split out a new view, use `bd create --parent PARENT_ID -t task` with a title, description, acceptance criteria, label `scene`, the applicable scope label and metadata. For example, an unused key on field 3 would have `{"scene":"V003.3","field":3,"kind":"View","name":"Hall return","scope":"Pre-Gate","observed":["stairs"]}`. Run `--refresh` to derive labels and publish the snapshot. Record a route and evidence when reached. Only the location parent owns its static placement inventory.

## Find every affected use

1. Query the feature with `bd list --all --flat -l feat-chair`. For technique changes, repeat with a label such as `tech-depth-order`. Filter the feature index by the same label. The field count excludes child views.
2. Open the family task such as `ct-fit-chair`. Filter the fittings table by feature or front ID. The chair at (64, 80) in M001 has front `33dfa1d44c5b`. Its foreground occurs on several backings. M399 shares the original site. M003 has the same chair front in another layout.
3. Check every affected layout and relevant state. Test at least two uses where possible, a different backing and a rejected case. Record results against the shared rule and the individual scene Beads. Reopen failed reviews.
4. To add observed details, merge the new feature names into the existing `observed` array on the scene. Define new mappings in [scene_features.py](../../native/ct/tools/scene_features.py) and run `--refresh`. Derived labels use `feat-`, `tech-` and `front-`. Add a task named `ct-fit-FEATURE` under `ct-fittings` when introducing a new detected fitting family.

### Evidence and limits

- **Signals** come from [field data](../../native/ct/src/data/field_places_tables.h), world records, native dispatch or static English command traversal. Field windows use inclusive tile limits. Script destinations include direct moves DF, E0 and E1. Variable destinations, battle calls, layer copies and scene requests are separate. Program calls are hexadecimal and may contain flags. Exit counts include inactive records. Script counts describe possible instructions, never play frequency.
- Ground signals count 16-dot cells in the starting window. Priority, known cap ink and tile animation count 8-dot cells. The scanner omits a background when its movement prevents direct alignment. Palette motion counts configured slots. Some signals are presence flags. A ladder or shape flag describes movement. A priority flag describes compositing. Cap ink suggests where to measure. None gives a physical wall height.
- **Observed** features are cues from previous review notes and reference work. **Candidates** count static fitting records. Features include broader families, so a side chair also matches `chair`. Technique labels are test leads. Inspect both layers at the live update before inferring an object, its depth or the success of its conversion.
- **Fittings** combines the residential recognizer on sets 2 and 38, the shared stall, table and cart recognizers on set 0, [reviewed single-tile props](../../world/chrono/tiles.json), declared castle and Cathedral parts and in-window chest table records. Count a site by layout and rectangle in source pixels. The same site can serve multiple field scripts. A field has its own palette, script and control state. A chest record locates its interaction tile. A matching residential chest print shares that record. A printed chest alone cannot establish that it opens. The script-controlled Chancellor chest needs an additional state check.
- **Front** groups matching foreground cells within a kind, size and tileset. A front with fewer than half its cells on nonzero map tiles stays ungrouped. **Pattern** also includes the backing. Both use tile references, palette slots, priority and flips. Actual palette colours may differ. Blanks mean insufficient alignment or evidence. Matching IDs suggest reuse. Different IDs can still share a rule, including flipped or partly covered variants. No source pixels or script bytes are exported.

## Reproduce the inventory

Follow [the build guide](../../TRUCE.md) for the local data, headers and the `build/room-survey` compiler command. From the root run the following.

```sh
build/room-survey build/linux/game.dat > build/room-survey.csv
cc -std=c11 -O2 -Wall -Wextra -Werror -Inative/ct/src native/ct/tests/scene_fittings.c \
    native/ct/src/video/guardia.c -lm -o build/scene-fittings
build/scene-fittings > build/scene-fittings.csv
python3 native/ct/tools/scene_catalog.py --check --game build/linux/game.dat \
    --rooms build/room-survey.csv --parts build/scene-fittings.csv
python3 native/ct/tests/scene_catalog_test.py
```

Use `--check` alone to validate the tracked tables without local data. After reviewing a classifier change, replace `--check` in the full scan with `--refresh` to update derived data on the live Beads and regenerate all tracked views. Inspect the diff, rerun affected routes and record gaps. A successful scan supplies no new visual approvals.
