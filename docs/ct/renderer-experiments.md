# Experiments on the opening routes

The [related projects](related-projects.md) suggested ways to infer geometry and check the result. We tested the underlying ideas with this port's live maps, object IDs and English controller recordings. The probes are independent implementations. The numbers below describe our data and approximations. They do not measure other players' accuracy.

## Adopted change

**Seven tent models now find their positions from the map.** Two blue domes, three rose domes, the mask tent and the open blue pavilion use the existing meshes, textures, lighting and collision. The detector replaces seven hand-set origins. It does not convert an arbitrary tileset.

1. Find a roof seam on the active upper layer. Require the complete sides and foot of the same tile family within the live scroll rectangle. Check the lining on the lower layer where a sign can replace the centre of the upper print.
2. Look for adjacent columns of opaque, high-priority pixels over blocked ground. Sample the ground shape at the centre of each 8-dot cell. Exclude exits, doors and ambiguous levels. The small domes require five cells per column. The mask tent needs thirteen. The base pattern selects the inset of the mesh origin.
3. Re-evaluate the evidence on every draw. On a partial match leave the painted source in place. Never erase a footprint on the strength of the top seam alone. Check the lower edge of the scroll rectangle for cropped runs.

| Field | Layout | Models | Probe frames |
| --- | ---: | --- | ---: |
| M005, lower square | 77 | Two blue, one rose, one mask | 20 |
| M439, upper square | 78 | Two rose | 16 |
| M006, Gato | 79 | One open blue | 1 |

All 37 inspections of those fields matched the previous origins. The origin coordinates are now regression expectations in the tests. The standalone model test moves each variant, breaks a support, removes a backing and clips an edge. A partial mask crest in M439 must not create another tent. M007 and M008 remain outside the roof recipe.

We compared the original presentation, the previous HD-2D renderer at `2bbcf01` and the candidate on the opening, tent, Gato and dance recordings. All 54 state samples matched. All 54 pairs of previous and candidate 800 × 600 Vulkan frames were byte-identical. This change improves automation while retaining the existing picture, including its limitations.

## What the experiments ruled out

The survey sampled **80 moments on 30 pre-Gate fields** using 22 recordings. Counts of pieces, groups and pixels include repeat visits and poses. They describe the sampled frames, not unique characters or assets.

| Method tested | Observation | Decision |
| --- | --- | --- |
| Collision runs and overhangs from The Rainbow Shell and Triggered Chrono | Looking only for neighbouring columns of five solid high-priority cells ending above low-priority art gave 20 possible joins in the lower square at update 6,350. It also gave 10 on the Telepod map at 15,150. | Use these runs as supporting evidence. Require a matching tile family before replacing artwork. Keep the machines clear. |
| A northern support for every overhead run | Of 1,237 priority-2 sprite pixel samples behind opaque high art on walkable cells, only 79 had a continuous high run to a solid northern neighbour. The sample includes more than foliage. | A northern support can help classify a canopy. It would miss many native occlusions as a general visibility rule. |
| Three-tile maximum from the Triggered Chrono notes, and a three-course back wall with a six-dot lip inspired by The Rainbow Shell | Even given our full measured span, the limits of 48 and 42 dots undershot all 20 residential field records. Thirteen measured 56 dots, two measured 64 and five measured 72. | Keep the supported floor-to-cap measurement plus window and storey clearance. These measured spans are our reference, not heights stored in the ROM. |
| Nearby sprite pieces as one billboard, inspired by HD-2D SNES | The proximity trial joined touching 16-dot pieces up to a 96-dot group extent. Of 1,478 pieces in 333 groups, 67 groups mixed native object IDs and 48 contained multiple priorities. At M439 update 13,200 one group combined four IDs. | Retain native object identity and per-piece priority. A group can contain several objects even if its silhouette is compact. |
| Whole-cell foreground masking | Of 77,538 opaque priority-2 sprite pixel samples, 6,460 crossed a cell containing high art. Only 3,103 intersected an opaque high pixel at that coordinate. | A cell mask alone would hide 3,357 additional samples. Keep alpha holes. This is a BG1/BG2 source-space check, excluding window masks, other sprites and projected depth. |

## Fixed 72 px walls

**Retired after review.** Keep the measured floor-to-cap span, window clearance and separate storey rise. The 72 px trial exposed window artwork above the frame at Porre Inn. The game now has one wall rule for generated residential rooms. The original comparison scripts and switch remain in the history at [c5339db](https://github.com/faughnn/chrono-trigger-hd2d/commit/c5339dbdd4311271a3d85c71cb811e80b843a1aa).

The Linux Vulkan test replayed all 25 atlas views of the 20 pre-Gate residential fields in original, current and fixed modes. The original and current frames matched the saved atlas byte for byte. Screen position, story state, layer controls, scroll and brightness were matched by update. Across both enhanced views, actor anchors, fitted boxes, pixel priorities, wall footprints and floor support outside the walls were unchanged. We checked 474,160 solid wall samples including repeated views. These measurements describe the geometry before projection. They cannot certify the final shading of every black edge.

| Current wall above floor | Views | At 72 px |
| --- | ---: | --- |
| 56 px | 5 | +16 px, including Truce Market and Lucca’s workshop |
| 59 px | 4 | +13 px, including Porre Inn |
| 64 px | 6 | +8 px, including the Truce Inn gallery |
| 66 px | 3 | +6 px, including both curtain states in Crono’s room |
| 72 px | 7 | All seven enhanced frame pairs were pixel-identical, including Crono’s kitchen |

**What to inspect.** At Truce Market (6,640), compare the top of the shelves with the lintel above the door. At Porre Inn (7,300), the taller backing reveals a second strip of the window above its frame. Before adopting a fixed height, separate the backing boards from the printed window wherever the family recurs. At Truce Inn (6,940), the 48 px landing puts the wall top at 112 px in the current renderer and 120 px in the trial. At Crono’s house (3,570 and 4,270), both 3D views draw Crono above the blanket while he sleeps. Track that separately on V002.1 and V002.2.

The trial matched story timing and stereo output for 28,200 updates through the first Gate. The [atlas capture](../../native/ct/tools/atlas_capture.py) now checks measured rooms on each new replay. It requires a generated mesh, a positive source span, a ceiling at least that high and a cap at ceiling plus storey rise. Every sampled solid wall must reach that cap, including foreground dividers. Inspect the final colour separately.

## Regression checks worth keeping

- **Truce Inn.** Following the same-position idea from the FFVI bridge test, align the overlapping parts of the three source views at 6,550, 6,940 and 7,250. All 45,312 shared support-height samples stayed constant as the camera moved. This tests view stability. A crossing with two traversable routes at the same coordinate still needs its own test.
- **Overworld and ferry.** Following the transition and fallback reports from squarepixels90 and snes2DHD, compare visible layers and brightness with an input-only selector. Of 421 consecutive updates from 5,900 to 6,320, 335 showed the overworld and 46 of those lacked normal walking control. Of 246 sampled ferry updates, 119 showed the world and all 119 lacked walking control. The existing renderer stayed active on all 454 visible samples, covering brightness 1 through 15 on both recordings. Ferry samples cover departure, selected sailing moments and arrival, not the whole sailing.

### What a visible world frame means

The overworld stays on screen after walking input stops and before it returns. If the view depended on walking control alone, the original map could briefly show through a fade. The probe checks that the display is on, brightness is positive and both expected world layers are visible. It then verifies that the enhanced world renderer ran. All 454 sampled frames passed, including 165 without normal walking control. A fully black screen is excluded. This checks renderer selection, not the colour of the final image.

A separate continuous English replay now checks every update on the walk to the port (5,942 through 6,322) and the outbound ferry (6,843 through 8,556). The null build logged 381 and 1,714 visible updates respectively with the enhanced renderer active. Each leg covered brightness 1 through 15. The test fails on a missing update or a fallback. Counts overlap the earlier samples. The return sailing and the Gate handoff still need separate coverage.

```sh
PORT_RESDIR="$PWD/build/null" python3 native/ct/tests/present.py "$PWD/build/null/ct" --branch ferry
```

## Reproduce

Use the [Linux Vulkan setup](../../TRUCE.md#build-on-linux), NumPy and a compatible pre-change build with the same converted data. Run from the repository root.

```sh
python3 native/ct/tests/relief_study.py build/relief-study --build build/linux --previous build/baseline
```

Omit `--previous` to skip the byte comparison. The script builds private probe executables and writes grids, captures, traces and `report.json` under the requested directory. Allow several GB of temporary space. The previous renderer only runs for the four comparison routes. Re-run the same command without `--build build/linux` to reanalyse the saved captures. The study checks the expected roof sites, matching state, brightness coverage, visible world fallbacks and changes at shared inn coordinates. Review any listed frame differences before accepting a new rule.

The standalone model, measurement and interior checks in [TRUCE.md](../../TRUCE.md#check-the-models-without-cartridges) passed. The English opening test matched story timing and both stereo mixes through 28,200 updates. The three dedicated fair branches passed with `--branch tent --branch dance --branch gato`. Linux Vulkan and null builds were tested. DXC was unavailable for Windows DXIL.

## Remaining work

Tree groves and several texture sampling locations are still authored. The original and enhanced views differ around the vendor cart in front of the Tent of Horrors at update 6,990 on the tent recording. Check both directions around that cart under `ct-rules.2`. Keep `ct-rules.4` open for grove boundaries and `ct-checks.3` for broader transition coverage. No location received a new score or approval from these experiments.

The [subsequent pre-Gate review](scene-reviews.md#before-the-first-time-jump) revisits the cart at 6,990, checks both sides of the crossing and records the live stall and sprite rules.
