"""Find co-occurring foreground tiles without assuming that each is an object."""
from collections import defaultdict
import json


def partners(key, sites, positions, families):
    """Reciprocal fixed adjacency at every distinct site, inside a shared window."""
    if len(sites) < 2:
        return []
    result = []
    for dx, dy in ((0, 1), (1, 0), (0, -1), (-1, 0)):
        peer = None
        for layout, x, y in sites:
            other = positions.get((layout, x+dx, y+dy))
            if not other or other[0] == key or not other[1].intersection(positions[layout, x, y][1]):
                break
            if peer is not None and peer != other[0]:
                break
            peer = other[0]
        else:
            if len(families[peer]) == len(sites):
                result.append((peer[1], dx, dy))
    return result


def inspect(ink, flags, count, blocked, backgrounds, outside):
    return (0 < ink < 256 and not flags and count == blocked and len(backgrounds) >= 2
            and outside >= 2)


def scan(db, source, scope, scenes):
    metadata = {(s, t): (ink, motion, label) for s, t, ink, motion, label in db.execute(
        'SELECT tileset,tile,ink,animated,label FROM tiles')}
    ground = {n: (blocked, door, shape == 30) for n, blocked, door, shape in db.execute(
        'SELECT id,fully_blocked,door,shape FROM ground_types')}
    covered = set()
    for scene, x, y, w, h in db.execute(
            "SELECT scene,x,y,width,height FROM instances WHERE origin!='tile-label'"):
        for j in range(y//16, (y+h+15)//16):
            for i in range(x//16, (x+w+15)//16):
                covered.add((scene, i, j))
    positions, families = {}, defaultdict(list)
    for scene in sorted(scenes & source.fronts.keys()):
        layout, ts, _, bounds, fg, bg, levels = source.fronts[scene]
        left, top, right, bottom = bounds
        for y in range(top, bottom):
            for x in range(left, right):
                key = ts, int(fg[y, x])
                if not metadata[key][0]:
                    continue
                pos = (ts, layout), x, y
                if pos not in positions:
                    families[key].append(pos)
                    positions[pos] = (key, set(), ground[int(levels[y, x])],
                                      int(bg[y, x]) if bg is not None else None)
                positions[pos][1].add(scene)
    previews = {}
    for key, sites in families.items():
        ink, moving, label = metadata[key]
        peers = partners(key, sites, positions, families)
        flags = set()
        if moving:
            flags.add('animated')
        if peers:
            flags.add('joined')
        if len(sites) == 1:
            flags.add('single')
        blocked, backs, outside = 0, set(), []
        for pos in sites:
            (_, layout), x, y = pos
            _, owners, (stop, door, ladder), bg = positions[pos]
            blocked += stop
            if door:
                flags.add('door')
            if ladder:
                flags.add('ladder')
            if bg is not None:
                backs.add(bg)
            if not any((scene, x, y) in covered for scene in owners):
                outside.append(pos)
        suggested = inspect(ink, flags, len(sites), blocked, backs, len(outside))
        db.execute('INSERT INTO tile_patterns VALUES (?,?,?,?,?,?,?,?,?,?)', (
            scope, *key, len(sites), blocked, len(backs), len(sites)-len(outside),
            json.dumps(peers), suggested, ' '.join(sorted(flags))))
        if suggested and not label:
            for pos in outside:
                (_, layout), x, y = pos
                for scene in sorted(positions[pos][1]):
                    db.execute('INSERT INTO leads VALUES (?,?,?,?,?,?,?)',
                               (scope, *key, scene, f'L{layout}-{x*16}-{y*16}-16x16', x, y))
        if scope == 'Pre-Gate' and (suggested or label):
            # A newly fitted parent can absorb a former lead. Keep all
            # contexts for that evidence even after the lead disappears.
            # Ordinary floor and wall art needs just one example on a phone.
            repeat = inspect(ink, flags, len(sites), blocked, backs, len(sites))
            examples = sites if repeat else sites[:1]
            previews[key] = [(min(positions[p][1]), p[1], p[2]) for p in examples]
    return previews
