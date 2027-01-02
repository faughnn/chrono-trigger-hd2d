"""Look for rendering evidence in the default field windows and event scripts."""
from collections import Counter, defaultdict
import struct

# One feature can require several independent techniques.
RULES = {
    'canopy': ('Separate foreground from trunks and supports. Preserve transparent gaps and machine visibility.',
        'awning canopy foliage tent tree'),
    'compatibility': ('Check native framing, transparency, text, controls and skip or return behaviour.',
        'menu movie overlay'),
    'depth-order': ('Keep each actor’s identity and piece priority. Compare opaque pixels and transparent gaps on both sides of the object.',
        'arch balloon-cart bed bell bench bridge canopy chair column counter counter-return curtain dish fence furniture machinery mug organ pot pennant pew post priority-cells railing right-chair shop-counter side-chair split-priority stool table tent tree'),
    'live-print': ('Compare each display with its own artwork on both layers. Reject a missing counter rail or cart backing.',
        'market-stall balloon-cart mug banquet dish'),
    'roof-support': ('Require a complete roof pattern, lining and supported opaque columns. Reject partial seams and keep Telepods visible.',
        'tent awning market-stall telepod'),
    'scroll-height': ('Compare support at the same map points as the camera moves. Test the upper and lower paths separately.',
        'two-storeys gallery-stairs short-landing bridge'),
    'visible-layers': ('Check both directions at every visible fade level, including updates without control. Flag an original-view flash by update.',
        'overworld panorama ferry fade'),
    'ground': ('Sample both halves of shaped cells. Reconcile supporting planes without guessing height.',
        'bridge gallery-stairs ladder moving-ground railing shaped-ground short-landing spikes stairs stairs-down stairs-up two-storeys'),
    'handoff': ('Inspect entry, exit and control changes frame by frame. Verify the return to play.',
        'battle dialogue ending event-travel exit fade ferry flight gate no-tileset race scene-program special-program title tunnel variable-travel warp world-script'),
    'layers': ('Check independent scroll, parallax, compositing and focus at the camera limits.',
        'drift panorama parallax priority-cells scroll-write separate-scroll third-layer'),
    'lighting': ('Check source position, restrained glow, contact shadows and readability during palette changes.',
        'candle daylight lantern-wall stained-glass torch window window-pane'),
    'motion': ('Use live frames and palettes. Keep static geometry stable while the art changes.',
        'animated-cells bell curtain fountain palette-cycle river water'),
    'openings': ('Carve door and exit clearances before raising walls. Test both movement directions.',
        'arch-door door door-mat doorway exit gatehouse'),
    'props': ('Fit complete silhouettes to supports. Restore the backing and test partial signatures.',
        'altar arch banquet bed bell bench bookcase bowl dish lab-drum cable cane-jar chair chest chest-scripted clock-panel column counter counter-return dining-table drawer fence fountain furniture icebox low-shelf machinery open-basket organ pew plant-pot post pot mug quilted-bed railing right-chair shelf shop-counter side-chair sofa-set stock stool table telepod throne wheel workbench writing-desk'),
    'record-audit': ('Trace the dispatcher and establish whether a distinct view is reachable.',
        'alias no-en-script no-tileset reserved unclassified'),
    'state': ('Rebuild changed layers and restore them after a return or reload. Compare before and after.',
        'chest chest-scripted curtain door doorway layer-copy passage spikes switch'),
    'wall-span': ('Measure connected caps in 8-dot steps. Add window clearance and storey rise separately. Check black edges on all sides.',
        'black-divider cap-ink stonework'),
    'world': ('Trace shorelines, landmark scale, destination prompts and transport against world layers.',
        'coastline ferry overworld panorama'),
}
BY_FEATURE = defaultdict(set)
for technique, (_, features) in RULES.items():
    for feature in features.split():
        BY_FEATURE[feature].add(technique)

FAMILIES = {
    'chair': 'side-chair right-chair', 'bed': 'quilted-bed', 'stairs': 'stairs-up stairs-down gallery-stairs',
    'table': 'dining-table banquet', 'machinery': 'lab-drum',
    'window': 'window-pane stained-glass', 'counter': 'shop-counter counter-return',
    'chest': 'chest-scripted', 'doorway': 'arch-door door', 'bookcase': 'low-shelf shelf',
    'railing': 'short-landing gallery-stairs', 'canopy': 'tent awning market-stall',
    'awning': 'market-stall', 'stock': 'market-stall balloon-cart mug dish', 'wheel': 'balloon-cart',
}


def associations(meta):
    features = set(meta.get('signals', {})) | set(meta.get('candidates', {})) | set(meta.get('observed', []))
    features.update(family for family, members in FAMILIES.items() if features.intersection(members.split()))
    if not features or features - BY_FEATURE.keys():
        raise ValueError(f"{meta['scene']} needs technique mappings for {sorted(features - BY_FEATURE.keys())}")
    techniques = set().union(*(BY_FEATURE[f] for f in features))
    return sorted(features), sorted(techniques)


def labels(meta):
    features, techniques = associations(meta)
    fronts = {'front-' + item['front'] for item in meta.get('fittings', []) if item['front']}
    return fronts | {'feat-' + f for f in features} | {'tech-' + t for t in techniques}


def ground_features(ground, counts, levels):
    shape, _, push, door, upper, _, a, apart_a, b, apart_b, lower, _ = ground
    if door:
        counts['door'] += 1
    if upper != lower:
        counts['split-priority'] += 1
    if push:
        counts['moving-ground'] += 1
    if shape == 30:
        counts['ladder'] += 1
    if 2 <= shape <= 29:
        counts['shaped-ground'] += 1
    if shape != 1 and not apart_a:
        levels.add(a)
    if 1 <= shape <= 29 and not apart_b:
        levels.add(b)


def survey(sections, fields, block):
    places = list(struct.iter_unpack('<4B2H5Bx', sections['place_records', 0]))
    layouts = list(struct.iter_unpack('<4I10B4b3B3x', sections['place_layouts', 0]))
    kinds = list(struct.iter_unpack('<12B', sections['ground_kinds', 0]))
    ground = [kinds[n] for n, in struct.iter_unpack('<H', sections['layout_ground', 0])]
    tiles = [t for t, in struct.iter_unpack('<H', sections['layout_tiles', 0])]
    # Known front fills in fair.c and guardia.c. A match is a cue to measure, never a height.
    caps = {2: {737}, 38: {737}, 4: {689}, 11: {386, 387, 498, 499}}
    cell_stats = {}
    for tileset in {p[1] for p in places[:496]} - {255}:
        cells = list(struct.iter_unpack('<HBB2x', block(sections, 'place_tile_sets', tileset)))
        moving = set()
        for i in range(12):
            start, = struct.unpack_from('<H', sections['place_moving_tiles', 0], (tileset * 12 + i) * 34)
            if start != 65535:
                moving.update(range(start, start + 4))
        stats = []
        for i in range(0, len(cells), 4):
            group = cells[i:i + 4]
            stats.append((sum(bool(p) for _, _, p in group), sum(t in moving for t, _, _ in group),
                          sum(t in caps.get(tileset, ()) for t, _, _ in group)))
        cell_stats[tileset] = stats

    results = {}
    for field, info in fields.items():
        counts = Counter()
        counts['exit'] = info['exits']
        if field >= 496:
            counts['overworld'] = 1
            if info['warnings']:
                counts['world-script'] = int(info['warnings'].split()[0])
            results[field] = dict(+counts)
            continue
        for key, feature in [('battle_calls', 'battle'), ('map_copies', 'layer-copy'), ('chests', 'chest')]:
            counts[feature] = info.get(key, 0)
        counts['special-program'] = len(info.get('program_calls', '').split())
        counts['event-travel'] = len(info.get('event_targets', '').split())
        counts['variable-travel'] = int('Variable destination' in info['warnings'])
        counts['scroll-write'] = int('Scroll limits written' in info['warnings'])
        counts['no-en-script'] = int('EN' not in info['scripts_available'])
        _, ts, _, palette, layout, _, left, right, top, bottom, full = places[field]
        if ts == 255:
            counts['no-tileset'] = 1
            results[field] = dict(+counts)
            continue
        spec = layouts[layout]
        w, h = spec[4:6]
        counts['third-layer'] = spec[10]
        counts['separate-scroll'] = int(bool(spec[11] or (spec[10] and spec[12])))
        counts['parallax'] = spec[13]
        counts['drift'] = int(any(spec[14:18] if spec[10] else spec[14:16]))
        counts['palette-cycle'] = sum(bool(sections['place_moving_colours', 0][(palette * 6 + n) * 10])
                                      for n in range(6))
        if full:
            left, right, top, bottom = 0, w - 1, 0, h - 1
        levels = set()
        for y in range(top, min(bottom + 1, h)):
            for x in range(left, min(right + 1, w)):
                ground_features(ground[spec[3] + y * w + x], counts, levels)
        counts['two-storeys'] = int({1, 2} <= levels)
        for layer in (0, 1):
            width, height = spec[4 + 2 * layer:6 + 2 * layer]
            if layer and (spec[11] or spec[13] or any(spec[14:16]) or (w, h) != (width, height)):
                # Cannot safely crop an independently moving background to the field window.
                continue
            for y in range(top, min(bottom + 1, height)):
                for x in range(left, min(right + 1, width)):
                    tile = tiles[spec[layer] + y * width + x]
                    priority, animated, cap = cell_stats[ts][tile]
                    counts['priority-cells'] += priority
                    counts['animated-cells'] += animated
                    if not layer:
                        counts['cap-ink'] += cap
        if not +counts:
            counts['unclassified'] = 1
        results[field] = dict(+counts)
    return results


def refresh(issues, fields=None, signals=None, fittings=None):
    """Update derived labels and evidence in memory. Keep review data and manual observations."""
    for issue in issues:
        m = issue.get('metadata') or {}
        if 'scene' not in m:
            continue
        if fields and m['kind'] in ('Field', 'World'):
            number = m['field']
            m['source'] = fields[number]
            m['signals'] = signals[number]
            if fittings is not None:
                m['fittings'] = fittings.get(number, [])
                m['candidates'] = dict(Counter(item['feature'] for item in m['fittings']))
        keep = {tag for tag in issue['labels'] if not tag.startswith(('feat-', 'tech-', 'front-'))}
        issue['labels'] = sorted(keep | labels(m))
