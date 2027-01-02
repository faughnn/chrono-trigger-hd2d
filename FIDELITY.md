# Chrono Trigger conversion rules

Apply these rules to every new tileset, room, overworld region and revision. A player should be able to follow a SNES walkthrough by sight. Keep map-specific coordinates, exceptions and comparison results in [scene review records](docs/ct/scene-reviews.md). Crono’s downstairs at `585b0b5` is the visual reference for detail.

## 1. Read the source before building geometry

1. Capture the native frame, its separate background layers, sprite priorities, tile IDs and flips. Record the ground shape, both storeys, exits, door and chest data. Compare the same tiles before and after each relevant event. Account for scripted objects that lack a chest or door flag.
2. Classify surfaces by their role in this tileset. Identify floor, raised landing, stairs or ladder, wall face, solid wall top, opening, lower floor or pit, independent object and screen effect. Determine which surface supports each object. Tile priority governs visibility. Ground levels govern connectivity. Neither supplies a physical height.
3. Establish reusable rules for tile families and connections before adding a room exception. Derive positions from live map coordinates. Use explicit anchors for composite art that has no reliable native identifier. Record the reason and an example. If a classification is uncertain, keep its original presentation until reviewed.

## 2. Build the room in world space

| Source evidence | Conversion rule | Reject the conversion if |
| --- | --- | --- |
| Repeating solid fill enclosing rooms or separating them | Give connected wall tops one elevation above every surface and prop in that interior. Carry it around north, east, south and west edges, corners and shared partitions. Join it to the room with separate faces. Keep the walkable mesh independent. | A foreground wall drops to floor level, a divider slopes with the stairs, or the next room bleeds through a seam. |
| Solid black room dividers | Render the cap and its exposed sides in opaque, unlit black (#000000). Keep the measured height, depth and occlusion on all sides. Preserve adjacent textured masonry and trim. | A grey or coloured rim, bevel, gradient, glow or blur appears in the fill, or a wall is lowered to hide an edge. |
| Black or dark pixels in doors, recesses, shadow, water or open space | Identify solid fill from the tileset and adjoining structure. Respect openings, exits, lower surfaces, animated changes and transparent holes. Keep outdoor sky, pits and lower floors at their own depths. | Brightness alone determines height, a doorway closes, a void becomes paving or an exit cue is lost. |
| Flat floor, runner, wall panel or masonry | Make each plane continuous. Keep folds on the original art boundaries. Preserve the layout, direction of travel and empty spaces. Cut away camera-facing walls enough to see the action while retaining their world height. | Any straight edge bends, the camera reveals a crack, or a rug creates a step. |
| Stairs, bridges, rails and balusters | Define landings and tread limits first. Use one elevation and one projected edge at each joint shared by adjoining pieces. Keep posts vertical, caps connected and transparent spaces open. Continue the backing wall under them where the source shows masonry. | A post floats, a rail ends short, corners separate during scrolling or a hole appears between a panel and its support. |
| Chest, table, bed, switch, organ or other solid prop | Lift the winning live pixels from either background. Give a solid object a readable top, front, visible sides and contact shadow. Use a folded or curved lid where appropriate. Anchor it to the support surface and preserve the original footprint and interaction tile. | The object reads as a decal, blocks the wrong tile, leaves a copy or hole beneath it, or jumps when its state changes. |
| Foliage, arches, overlapping actors and moving parts | Preserve alpha silhouettes, flips, palette animation and the priority of upper and lower sprite halves. Keep collision and scripts authoritative. | A moving character is cut in half incorrectly, a canopy blocks the path visually, or a switch and its visible mechanism disagree. |
| Open ground and scenery around landmarks | Check each added object against the original layers. Preserve gaps, low planting and the full silhouette of machinery. Keep script-controlled effects at their native priority until the game reveals them. | A decorative model has no matching source object, extra foliage hides an interaction, or an effect is visible before its cue. |

## 3. Automate the measurement

1. Inventory the current walk region and active exits. Re-scan on the other side of a field crossing. Verify candidates by normal play. An entrance can have several triggers, one location can contain several rooms and a script may turn the party back before an exit. Track these distinctions in the route tests.
2. Read the loaded layout and tileset separately from the story location. Reuse geometry when both sources match. Read the current layers again after doors, cutscenes, palette changes or a load. An existing model is a reference to check against the cartridge.
3. Use the current scroll rectangle. Split stacked rooms at uninterrupted bands of structural fill. For each column count 8-dot cells from the bottom of a solid cap down to the first reliable floor sample. Test the actual half tile against its ground shape. Skip openings and ambiguous levels. A complete skirting, window base or stair joint can establish the floor behind a blocked object.
4. Require agreement from adjacent columns and report support for the chosen span. Record the measured distance, the elevation of the supporting storey and any minimum clearance for windows and objects separately. Keep the cap level on every side. Recheck outliers against the backing under furniture. A missing measurement stays open.
5. Match repeated fittings by several neighbouring tiles and their layer relationships. Keep the texture on the original pixel grid, including flips, holes and animation. Look for art divided between the backgrounds. Preserve the floor behind the lifted pixels. Reject partial matches where two rooms touch.

6. Resolve the ends of a run before building its surface. Look for an independent cap, a turn on either or both sides, a shared wall termination or a cut at a scroll limit. Check the texture and support height on both sides of each joint. A short stairwell can end a wall run that started several rows earlier. Clip its geometry and its source print together.
7. For overlapping fittings, identify the support first. Read the winning foreground through native priority and alpha, restore the supporting print and project the object once. Root a multi-cell object at its foot, even across a corner. Keep transparent holes through a raised rim. At a row of similar stalls, match the valance and counter rail independently. Read each display between those edges. A shared mesh must never force all vendors to sell the same goods. Test a removed print over a retained support and a lost support beneath a retained print.
8. When a tile spans a staggered row, check individual cells for complete vertical runs. Retain the source spacing, cap, contact and material at each base. Preserve an incomplete run, a clipped neighbouring view and any uncovered path. Do not add a convenient model to fill a gap. Check the original number of objects and their different contents on repeated layouts.
9. Check clearance in the projected image when fitting a model around an animated actor. Measure the distance from the supporting footprint to the original opening. Project that span at the selected pitch and compare the highest and lowest poses. Test the final composition with the actor visible and with the opening empty.

10. For a canopy above a path, require evidence of the roof family and its supports before cutting out the painted print. Test both sides, a missing backing, a clipped seam at a scroll boundary and a neighbouring landmark. A solid run alone cannot distinguish trees, roofs and machines. Group actor pieces by native identity and preserve each piece’s priority and transparent edges.

11. Test the visible pixels at the original coordinates and priority. A single opaque dot in an 8 by 8 cell cannot hide an entire sprite piece. Count the rejected pixels separately from the rendered result. Select the first opaque sprite pixel before applying background priority. An earlier low-priority piece can mask a later figure even when a background hides that piece. Test both flips, a transparent gap, a partial overlap and clean separation as the actor moves.
12. Detect a visible overworld from its live layers and nonzero brightness even while the player has no input. Check every update through both fades and scripted travel. Report missing updates as well as fallbacks. Also inspect the final frames for colour and geometry changes.

13. Reconcile old repeat leads by tileset, layout and position after each new recognition rule. A lead that disappears under a larger fitting still needs a label and evidence. Keep isolated props, joined pieces and painted decoration distinct. An ID in another tileset needs separate evidence.
14. Test the support and the model separately. An aligned backing and an unambiguous footprint can establish a support. Require a live model with the correct family and source placement in a lit native camera window for replay credit. Inspect the projected image for missing parts, duplicates and unexpected occlusion, including at the screen edges. Keep rule reviews, visual checks and location approval independent of inventory coverage.

## 4. Camera, light and pixel art

| Adopt as a rule | Check against the original |
| --- | --- |
| Keep pixel art lossless. Use nearest sampling on in-focus source texels, with filtering on light, shadows and deliberate defocus. | Compare a face, a sign and a repeated floor motif at full size. Keep native colours and texel density, including small details in large atlases. |
| Choose a downward camera and a narrow perspective by matching landmarks. Move the lens and actors together. Keep speakers and the playable plane sharp, with gradual blur towards distant and near edges. | Measure projected steps, doors and sightlines at both scroll limits. Keep the original relative sizes of the world map, fields and people. Avoid a single camera angle, field of view or doorway scaling script for every scene. |
| Anchor light to a visible source or to outdoor daylight. Use contact shadows, soft fill, restrained highlight glow and gentle corner shading. | Check a bright pane and a shaded face through a fade. Keep detail in shaded art and the solid divider dark. Reject floating beams, clipped colour, lighting over text or a new light without a source. |
| Test complete occlusion before considering a cutaway. | A prop between the camera and the party should hide the right pixels. Preserve native concealment. If new geometry hides a required cue, cut only the obstructing portion and verify both directions of travel. |

Trial sprite lighting, light shafts and shaped foliage on matched moving samples before enabling them across a tileset. Preserve the character palette, silhouette and contrast. Leave lens flares, blanket desaturation, arbitrary texture resizing and fixed engine-specific bloom values out of the default pass.

## 5. Prove the rules generalise

- Check geometry before applying lighting and focus. Show the isolated pieces and a height view for difficult joins. Sample the wall elevation on every side of a room and across its shared dividers, independent of screen position. Verify all other surfaces stay below the cap.
- Compare the final colour of the cap and side faces with the original black fill, including corners near light sources and foreground edges. Verify the same height readings before and after a material change.
- Exercise the same tile family in a second room where available. Test an open and closed chest, a scripted equivalent, a genuine opening beside solid fill and at least one dark surface that must remain low. Move through each join in both directions. Check both scroll limits and any independent camera pan.
- Check nearby and distant actors, bright and dark palettes, room transitions, dialogue, battle handoff and return. A palette fade must never change geometry. Unsupported effects keep the native compositor.
- Save matching original, previous and candidate views at the same update. Include a wide shot, close interaction and movement or dialogue. Inspect full resolution and a phone-sized copy. Record map, tileset, revision, update, platform, exception and test result.
- Mark a comparison as inspected only after looking at both frames. Check for missing and extra objects on each side of the main landmark, then check the gaps between them. Record visible differences separately from replay results.
- Treat a failed rejection condition, changed walkable route, misplaced interaction, substituted landmark texture, obscured prompt or event or game-state difference as a blocker. An untested check stays open. Do not approve the rest of a route by averaging scores.

For a restoration check, use a separate save directory and copy the same display settings. Compare field, story, scroll, party and dialogue, then compare the rendered pixels against an uninterrupted recording with the same renderer, filter and update. Recheck after the next transition. Record which states were actually reloaded. Report a score estimate and any open mandatory checks separately from final approval.

### Residential benchmark

Keep both floors of the hand-built house available using `CT_TRUCE_REFERENCE=1`. The English game supplies the contents, layout, timing and colours. The reference shows the level of detail expected from automatic construction. Use the same input recording, update, viewport and filter for all three views. Never place a prop using the reference camera or a field number.

| Existing score | Required evidence in the generated view |
| --- | --- |
| Layout and artwork | Check each bed, window, cabinet, chair, clock, dish, rug and opening against both live layers. Require the same count, facing and supporting surface. Preserve the gaps behind and between them. Check the original before copying any detail from the reference. |
| Architecture | Compare both sides of each landing, the bed notch, cupboard line, stair recess and black perimeter. Check the surveyed span separately from lintel clearance. The cutaway must leave the playable floor visible without floating edges. |
| Independent objects | Look under the table and through the balusters. Require distinct legs and supports, a raised seat and back, a shaped quilt, continuous stair rails and separate worktops where the source has them. A high face count alone earns no credit. |
| Light and framing | At the same update compare the closed curtains, open curtains, light on the floor, falloff behind furniture and actor contact shadows. Count visible light sources. Avoid double lamps and windows. Keep the same subject in focus in both neighbouring residences. |
| Play | Inspect waking, getting out of bed, the landing change, dialogue and leaving home. Move past each type of raised object from both sides. A backing, shadow or hidden layer must never draw over the actor in an open passage. |

For rooms that show more than one floor at a time, require all of the following.

- Locate both ends of a stair run. Confirm the walkable halves and the connections to each landing. Measure the exposed wall between them on adjoining intact columns. Use the measured rise for the floor, rail ends, lights, shadows, actors and furniture. Keep the outer black cap above the upper floor. Reject a lone rail, a broken diagonal or a missing connection.
- Replay the approach, climb, turn, doorway crossing and return when available. Compare the last closed and first open state. A pose passing through an opening should disappear behind the original high pixels and emerge once on the other side. Check the lintel from both rooms.
- Compare matching window openings before and after script changes. A curtain change must leave the opening and beam height stable. When the bottom row shares pixels with a headboard, verify that the posts stand in front of the glass, the wall has no second painted bed and the light still reaches the floor. Check a second layout and a damaged pattern.

Repeat the successful recognition in a different layout, including a mirrored kitchen or additional bed. Test a deliberately damaged signature and a script-driven change. A fallback keeps the previous view playable and must be listed separately in the review. Withhold approval until every existing sign-off requirement and these checks pass. Extend a shared rule when a comparison fails.

## Sign-off

Capture the same update with the enhanced view on and off, using the same game data, inputs, camera scroll and aspect ratio. Keep a wide frame, a close interaction and a frame with movement or dialogue. Check a phone-sized copy and inspect the original pixels at full size. Score each row at full, half or zero credit for complete, partial or failed work. Require **90/100 per location** and pass every mandatory check. Log the map, update, score, reason for any deduction and a comparison. Never average a weak room into a passing route.

| Points | What earns full credit |
| ---: | --- |
| 25 | **Layout**. Count doors, steps, furniture, trees and paths. Compare footprints against the source map in tile coordinates. Trace the walk between landmarks. Preserve empty spaces, gaps and asymmetry. |
| 25 | **Cartridge artwork**. Inspect the motifs, outlines, repeated tiles and colour families at the focus plane. Use the live tiles, palette and flips. Animated water, doors, switches and opened chests must follow game state. |
| 10 | **Architecture**. Trace the carpet edges, corners and masonry while moving. Straight edges may converge with perspective. Reject bends, extra steps, rounded corners on square posts and walls that climb with nearby stairs. |
| 5 | **Independent objects**. Check bases and silhouettes. A vase sits on a tabletop. A rail has air between its posts. Verify that raising a prop leaves a continuous floor and does not change the wall behind it. |
| 10 | **Light**. Name the source in the scene. Shadows start at the foot of the caster. Compare lit and shaded swatches. Keep dark doorways readable and highlights out of the dialogue. |
| 10 | **Focus and framing**. Check geometry before blur. Keep the player, speakers, nearby details and exit cues readable. Use gradual focus changes across scenery and actors. Inspect both scroll limits for duplicates or exposed edges. Keep text sharp. |
| 15 | **Play**. Enter and leave in both views. Talk, fight, collect items, save and reload where allowed. Check party followers, dialogue, transitions and original-view switching. Compare story timing and audio on a deterministic replay. |

## Per-location scorecard

| Map and update | Layout /25 | Artwork /25 | Architecture /10 | Objects /5 | Light /10 | Focus /10 | Play /15 | Total /100 | Blockers, deductions and comparison |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| Location, revision, renderer | | | | | | | | | |
