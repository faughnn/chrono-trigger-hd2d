# Conversion atlas

Use [Beads](../../.beads/README.md) to record work. The three tables are read-only views of the same issues.

| Index | What to look up |
| --- | --- |
| [Scenes](scenes.csv) | Stable scene key, Bead, scope, status, score breakdown, checks, evidence, remaining work, features and technical facts |
| [Feature index](feature-index.csv) | A feature or technique, the relevant checks, pre-Gate subset and all matching scene and issue IDs |
| [Fittings](fittings.csv) | Each placement, family task, field task, layout coordinates, shared front and exact two-layer matches |

To create a searchable, offline phone view of the tracked snapshot, run the following from the root. No game files or database are needed.

```sh
mkdir -p build
python3 native/ct/tools/scene_catalog.py --check --html build/atlas.html
```

Open the file and select a scene to see its scorecard and links to matching records. **Pre-Gate** shows the current work. **All scenes** includes future work. **Fittings** groups by family. Select a front or both layers to follow a match. Search by map number, name, Bead, `layout-60`, `tileset-2` or `feat-chair`.

## What counts as a scene

The initial index has **600 review records**. This includes possible and non-playable records. Reachability needs a normal controller route. A location can contain multiple views and change during play. Add a child when a new room, scroll window, visit or event state needs separate proof.

| Key | Count | Interpretation |
| --- | ---: | --- |
| M000 to M495 | 496 | Field records, including staging, alternate endings, empty and uncertain slots |
| M496 to M503 | 8 | World records. Their W layout IDs use a separate map table |
| M504 to M510, M511 | 8 | Seven modulo-eight aliases and a reserved arrival value. World exits use 511 to start a script |
| P00 to P15, T0 to T3 | 20 | Sixteen native scene programs and four tunnel forms |
| V | 33 | Individually tracked views from prior review work. Initial split of 21 before the Gate and 12 on the medieval route |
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
- **Fittings** combines the residential recognizer on sets 2 and 38, declared castle and Cathedral parts and in-window chest table records. Count a site by layout and rectangle in source pixels. The same site can serve multiple field scripts. A field has its own palette, script and control state. A chest record locates its interaction tile. The script-controlled Chancellor chest needs an additional state check.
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
