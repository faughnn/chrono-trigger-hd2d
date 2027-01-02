# Working on the HD-2D conversion

Read [FIDELITY.md](FIDELITY.md) and [the route notes](TRUCE.md) before changing the renderer. The current review covers every normally reachable place in 1000 AD from waking up through Crono's first Gate departure. Include optional routes, revisits, temporary event states, transport, indoor passages and shared maps. Keep later work intact.

## Track the work in Beads

Use [Beads](.beads/README.md) as the scene checklist. Start with `bd ready -t task -l pre-gate` and claim the relevant issue. Search the [conversion atlas](docs/ct/scene-catalog.md) by feature, technique, fitting front, layout and tileset before changing a shared rule. Record the affected fields, exceptions and negative tests. Keep later routes deferred while the pre-Gate review is active.

Create a separate view under its field for a newly discovered room or significant state. Keep detected candidates, review observations and verified route evidence distinct. Update the seven marks and six checks on the issue. Reopen affected approvals if evidence changes. Run `python3 native/ct/tools/scene_catalog.py --export` and `python3 native/ct/tests/scene_catalog_test.py` before committing tracker changes. Use the documented refresh for feature changes. Commit the issue snapshot and generated tables together.

Only publish the artwork-free `world/atlas.sqlite` database through the [full Atlas export](world/README.md#publishing-the-shared-index-and-progress-images). Run `python3 world/test_shared.py` before committing a new index. Keep decoded images, map cells and ground grids in private builds under `build/`. Test `world/local.py` from a clean checkout after changing the schema, extraction or local restore.

## Start with the cartridge

- Capture the original view at a reproducible update. Check both backgrounds, foreground and sprite priorities, flips, collision, exits and script changes. Use the user's local data. Keep ROMs, converted assets, saves and captures out of Git.
- Preserve the original footprint, art, open spaces and sightlines. Lighting, focus and perspective may change. Every prop or decoration needs source evidence. For example, the fair has striped awnings and a clear entrance. Do not invent hanging flags.
- Keep gameplay, events, movement, collision, input timing and audio independent of rendering. Use the live game state. Retain the original view toggle and a safe fallback for unsupported effects. Calibrate framing, texel density and light against matched game frames using the camera and lighting checks in FIDELITY.md.

## Automate the conversion

- Keep a repeatable pipeline. Enumerate routes and states, extract evidence, classify surfaces and openings, measure, build, light, replay and compare. Add diagnostics to the converter or renderer so the next map can use the same process. Avoid a growing list of hand-placed coordinates.
- Use the game's data for what it actually encodes. Read the place record, tileset and current scroll limits, both live map layers and their 8-dot cells, shape-dependent ground at the sampled point, both storeys, sprite priority, doors, exits, chests and script changes. A ground level describes connectivity. A priority bit describes compositing. Neither gives a physical Z distance.
- Solve for a reusable tile family, layer relationship or layout first. Search for every use, including the same layout in another era. Share the geometry rule while reading each location's live textures and palette. Test at least two uses when available.
- For residential interiors follow the [three-view benchmark](FIDELITY.md#residential-benchmark). Keep the hand-built reference available. Run the generated house and both nearby homes through the same rules. Check the trace for fallback before counting a room as converted.
- Measure in unprojected map coordinates. Count from the solid cap to the supporting floor in 8-dot cells. Check adjacent columns, trim, doors and changes of storey. Carry the supported height around the whole connected divider. Never infer height from screen position or darkness.
- Separate a character's supporting ground from scenery. Preserve native upper and lower priorities for painted layers. Depth-test all eligible figures against solid geometry, including transparent edges. Check movement in front of, behind and through openings.
- When evidence disagrees, preserve the source presentation and report the gap. Document each necessary hand-authored exception with the failing rule, source evidence and a regression case in [scene reviews](docs/ct/scene-reviews.md). Fix the general rule when the same exception repeats.
- For each rule record the input signal, inference, sample count or confidence, rejected cases, fallback and affected layouts. Include a negative test such as a dark doorway beside a solid cap. Invalidate derived data when its source changes, including during script events and save restoration.

## Verify and report

- Prove access with ordinary controller inputs from a new game. An exit table alone cannot prove a route. Record barriers and any branches still unchecked. Re-run the affected routes after a rule changes.
- Save matched original, previous and current frames. Inspect at full size and phone size. Check fades frame by frame in both directions, including loss of control, plus dialogue, alpha holes and scroll limits. Keep the enhanced view on every compatible visible frame.
- Run the relevant renderer tests and the English opening replay. Record exact commands, results, unresolved differences and the distinction between reached, rendered and visually approved. Apply the per-location sign-off in FIDELITY.md.
- Score layout, cartridge artwork, architecture, independent objects, light, focus and framing, and play using the weights in FIDELITY.md. Approval needs at least 90/100 **per location**, all mandatory checks and no unresolved blocker. Never treat a successful replay as a visual pass. Update the rubric and tests together when the process changes.
