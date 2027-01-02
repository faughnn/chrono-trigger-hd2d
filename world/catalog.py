"""Build the scene graph and measure coverage with explicit evidence."""
from collections import defaultdict
import json


def insert_scenes(db, records, config, weights, checks):
    locations = {}
    for era in config['eras']:
        db.execute('INSERT INTO eras VALUES (?)', (era,))
    for era, place, ids in config['locations']:
        loc = db.execute('INSERT INTO locations(era,name) VALUES (?,?)', (era, place)).lastrowid
        for field in ids:
            if field in locations:
                raise ValueError(f'Duplicate location for {field}')
            locations[field] = loc
    for row in records:
        scene, field, kind = row['scene'], row['field'], row['kind']
        parent = f'M{field:03}' if kind == 'View' else None
        db.execute('INSERT INTO scenes VALUES (?,?,?,?,?,?,?)',
                   (scene, row['name'], kind, row['scope'], parent, locations.get(field), row['bead']))
        db.execute('INSERT INTO reviews VALUES (?,?,?,?,?,?,?,?)', (
            scene, row['review'], row['total'] if row['total'] != '' else None,
            json.dumps({k: row[k] for k in weights}), json.dumps({k: row[k] for k in checks}),
            row['revision'], row['evidence'], row['findings']))
        if kind in ('Field', 'World'):
            db.execute('INSERT INTO maps VALUES (?,?,?,?,?,?)', (
                scene, row['layout_id'], row['palette'], row['script'] if row['script'] != '' else None,
                row['scroll'], row['signals']))
    for row in records:
        if row['kind'] in ('Field', 'World'):
            for key in ('exit_targets', 'event_targets'):
                for target in row[key].split():
                    if int(target) < 504:
                        db.execute('INSERT INTO travel VALUES (?,?,?)',
                                   (row['scene'], f'M{int(target):03}', key))
    for k in config['categories']:
        db.execute('INSERT INTO categories VALUES (?)', (k,))
    for k in config['materials']:
        db.execute('INSERT INTO materials VALUES (?)', (k,))


def objects(db, config, placements, support):
    anchors = {kind: k for k, kinds in config['anchors'].items() for kind in kinds}
    grouped = defaultdict(list)
    for f in placements:
        scene, kind, origin = f['scene'], f['feature'], f['origin']
        ts = 'F' + str(f['tileset'])
        variant = '/'.join((ts, kind, origin, f['front'] or f['site']))
        db.execute('INSERT INTO object_variants VALUES (?,?,?,?,?) ON CONFLICT(id) DO NOTHING',
                   (variant, kind, ts, f['front'], origin))
        identity = '/'.join((scene, f['site'], kind))
        # Sample only aligned layers, never the closest visible neighbour.
        layers = dict(db.execute("""SELECT l.layer,c.tile FROM layers l JOIN cells c ON c.plane=l.plane
            WHERE l.scene=? AND l.layer IN (1,2) AND l.aligned AND c.x=? AND c.y=?""",
                                 (scene, f['x']//16, f['y']//16)))
        grouped[scene].append(dict(f, id=identity, upper=layers.get(1), lower=layers.get(2)))
        basis = {'chest-table':'native', 'authored':'authored', 'tile-label':'recognized'}.get(origin, 'inferred')
        db.execute('INSERT INTO instances VALUES (?,?,?,?,?,?,?,?,?,?,?)', (
            identity, scene, variant, f['site'], f['x'], f['y'], f['width'], f['height'], f['pattern'], origin, basis))
        db.execute('INSERT INTO observations(scene,instance,property,value,basis,source) VALUES (?,?,?,?,?,?)',
                   (scene, identity, 'family', kind, basis, f['family']))
    for scene, items in grouped.items():
        for f in items:
            edge = support(f, items, anchors)
            if edge:
                db.execute('INSERT INTO relationships VALUES (?,?,?,?,?,?)', (scene, f['id'], *edge))


def validate(db):
    bad = db.execute('PRAGMA foreign_key_check').fetchone()
    if bad:
        raise ValueError(f'Orphaned record in {bad[0]}')
    cycle = db.execute("""WITH RECURSIVE tree(root,node) AS (
        SELECT child,parent FROM relationships WHERE parent IS NOT NULL
        UNION SELECT tree.root,r.parent FROM tree JOIN relationships r ON tree.node=r.child)
        SELECT root FROM tree WHERE root=node LIMIT 1""").fetchone()
    if cycle:
        raise ValueError('Support cycle at ' + cycle[0])
