"""Measure distinct artwork and positions. Keep unobserved scopes empty."""
from collections import defaultdict
import json

TITLES = {
    'tiles': 'Foreground tiles labelled',
    'identified': 'Object candidates identified',
    'support': 'Objects linked to a support',
    'models': '3D targets matched in replays',
    'rules': '3D targets with reviewed rules',
    'views': 'Named views visually checked',
    'approved': 'Locations fully approved',
}


def measure(db):
    artwork = defaultdict(set)
    labels = set()
    for scene, ts, tile, name in db.execute("""SELECT scene,u.tileset,u.tile,label FROM tile_usage u
            JOIN tiles t USING(tileset,tile) WHERE u.layer=1 AND in_window>0 AND t.ink>0"""):
        artwork[scene].add((ts, tile))
        if name:
            labels.add((ts, tile))
    named, linked, targets, models, rules = (defaultdict(set) for _ in range(5))
    for scene, key, site, family, edge, target, model, verified in db.execute("""
            SELECT o.scene, v.tileset, o.site, o.family, o.relation, o.model_target, o.modeled, o.verified
            FROM objects o JOIN object_variants v ON o.variant=v.id"""):
        item = key, site, family
        named[scene].add(item)
        if edge:
            linked[scene].add(item)
        if target:
            targets[scene].add(item)
            if model:
                models[scene].add(item)
            if verified:
                rules[scene].add(item)
    leads = defaultdict(set)
    for scope, scene, key, site in db.execute('SELECT scope,scene,tileset,site FROM leads'):
        leads[scope, scene].add((key, site))
    views = defaultdict(dict)
    for view, parent, checks in db.execute("""SELECT id,parent,checks FROM scenes JOIN reviews ON scene=id
            WHERE kind='View' AND status!='Excluded'"""):
        views[parent][view] = json.loads(checks)['visual_ok'] is True
    maps = {s: (scope, status) for s, scope, status in db.execute("""
        SELECT scene,scope,status FROM maps JOIN scenes ON scene=id JOIN reviews USING(scene)
        WHERE status!='Excluded'""")}
    active = {s for s in maps if maps[s][0]=='Pre-Gate'}
    groups = {s: {s} for s in maps}
    groups.update({'Pre-Gate': active, 'All': set(maps)})
    for key, fields in groups.items():
        def count(table):
            return len(set().union(*(table[s] for s in fields)))

        scope = 'Pre-Gate' if key == 'Pre-Gate' or key in active else 'All'
        unknown = len(set().union(*(leads[scope, s] for s in fields)))
        tiles = set().union(*(artwork[s] for s in fields))
        states = [value for s in fields for value in views[s].values()]
        found, applicable = count(named), count(targets)
        values = {
            'tiles': (len(tiles & labels), len(tiles)),
            'identified': (found, found + unknown),
            'support': (count(linked), found),
            'models': (count(models), applicable),
            'rules': (count(rules), applicable),
            'views': (sum(states), len(states)),
            'approved': (sum(maps[s][1]=='Approved' for s in fields), len(fields))
        }
        db.executemany('INSERT INTO coverage VALUES (?,?,?,?)',
                       ((key, k, *v) for k,v in values.items()))


def summary(db):
    rows = {}
    for scope, metric, num, den in db.execute('SELECT * FROM coverage ORDER BY scope,metric'):
        rows.setdefault(scope, {})[metric] = [num, den]
    return rows
