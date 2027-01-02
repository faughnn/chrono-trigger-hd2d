# Conversion work in Beads

Use [Beads 1.5.1](https://github.com/steveyegge/beads/releases/tag/v1.5.1) from the repository root. The CLI is `bd`. This checkout uses embedded Dolt and prefix `ct`. Keep the existing Git hooks. The project already has configuration and a tracked issue export.

## First use in a fresh checkout

```sh
bd import
bd status
bd ready -t task -l pre-gate -n 8
```

The first import creates the local store from [issues.jsonl](issues.jsonl). No separate server or remote is required. Do not initialize a second project. Git carries a snapshot of issues, labels, comments and relationships. There is no live database sync between machines. After pulling someone else's snapshot, check for unexported local work before importing. Newer timestamps win for issue data, ties keep local data and relationships merge. Coordinate work on the same Bead and review the diff before committing.

## Work from a review

```sh
bd show ct-gate
bd list --parent ct-fair
bd show ct-lab.3 --json
bd list --all --flat --label feat-chair
bd list --all --flat --label tech-wall-span
bd list --all --flat --label front-33dfa1d44c5b
```

- `ct-gate` tracks **Before the First Time Jump**. Its six regional groups cover the 31 opening locations. A field can have multiple view children.
- `ct-checks` tracks reproducible captures, restoration and fades. `ct-rules` tracks shared renderer changes.
- `ct-survey` holds deferred records for other routes, special programs and compatibility. `ct-fittings` holds one validation task per recognized family. Include `--all` to see deferred reviews.
- Find a task with `bd ready`. Claim it with `bd update ID --claim`. Add a prerequisite with `bd dep add BLOCKED_ID PREREQUISITE_ID`. Update scores and evidence on the scene Bead using [the catalogue guide](../docs/ct/scene-catalog.md).
- Close a review with `bd close ID --reason "..." ` only when its child views, mandatory checks and evidence support closure. If validation fails, correct the record or reopen it with `bd reopen ID`.

## Save the work

```sh
python3 native/ct/tools/scene_catalog.py --export
python3 native/ct/tests/scene_catalog_test.py
bd dep cycles
git diff --stat
```

Use `--refresh` in place of `--export` after changing observed features or technique mappings. Commit the tracked snapshot with the three catalogue CSVs. Keep the local database, credentials, binaries, ROMs and captures outside Git.
