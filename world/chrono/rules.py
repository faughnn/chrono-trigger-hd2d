"""Interpret the room, market and chest detectors and their replay probes."""
import json


def definitions(db, config):
    materials = {kind: k for k, members in config['materials'].items() for kind in members}
    for category, kinds in config['categories'].items():
        for kind in kinds:
            db.execute('INSERT INTO object_types VALUES (?,?,?,?,?)', (
                kind, category, materials.get(kind), kind not in config['surface_only'],
                config['lights'].get(kind)))
    for rule in [
            ('room-plan', 'Generated interior', 'Require an on-screen matching room plan box'),
            ('market-plan', 'Live display geometry', 'Check the rail or cart and its backing in play'),
            ('authored', 'Authored part', 'Compare live placement with its source rectangle'),
            ('chest-table', 'Native interaction', 'Check each state before inferring geometry'),
            ('tile-label', 'Single foreground object', 'Check the supporting surface before raising it')]:
        db.execute('INSERT INTO conversion_rules VALUES (?,?,?)', rule)


def support(f, neighbors, anchors):
    kind = f['feature']
    ts, upper, lower = f.get('tileset'), f.get('upper'), f.get('lower')
    if f['origin'] == 'tile-label':
        if ts != 0:
            return None
        x,y = f['x'], f['y']
        overlaps = [g for g in neighbors if g is not f and x < g['x']+g['width'] and x+16 > g['x']
                    and y < g['y']+g['height'] and y+16 > g['y']]
        if overlaps:
            if len(overlaps)!=1:
                return None
            g = overlaps[0]
            u,v = x-g['x'], y-g['y']
            if not (0 <= u <= g['width']-16 and 0 <= v <= g['height']-32):
                return None
            if g['feature']=='market-stall' and v>=32 and lower in (454,455,456,457,470,471,472,473):
                return 'on', None, g['id'], 'display backing above paired rail'
            if g['feature']=='banquet' and g['width']==48 and lower==320+v+u//16:
                return 'on', None, g['id'], 'continuous wooden tabletop and paired feet'
            return None
        if lower in (467,468,469,483,484,485,499,500,501):
            return 'on', 'ground mat', None, 'patterned ground cloth outside display bounds'
        if lower in (256,257,272,273,346):
            return 'on', 'floor', None, 'paving or stair tread outside display bounds'
        return None
    if ts==2 and kind=='chest' and (upper in (510,511) or (upper==0 and lower in (510,511))):
        return 'on', 'floor', None, 'residential chest print at floor level'
    if f['origin']=='room-plan' and ts in (2,38):
        if kind=='bowl' and upper==455 and lower in (163,197,199):
            return 'on', 'floor', None, 'fruit basket above exposed floor boards'
        if kind=='lab-drum' and ts==38 and upper in (406,439):
            return 'on', 'floor', None, 'complete workshop cylinder with bottom socket'
        if kind in ('railing','short-landing'):
            return 'attached', 'landing', None, 'matched stairwell joint or continuous baluster row'
        if kind in ('stairs-up','stairs-down','gallery-stairs'):
            return 'attached', 'floor', None, 'matched stair and landing footprint'
    if kind in anchors:
        anchor = anchors[kind]
        return ('attached' if anchor == 'wall' else 'on'), anchor, None, 'inferred from family'
    return None


def evidence(db, plan, frames, reviews, names):
    for route, shots in plan.items():
        for tick, shot in shots.items():
            db.execute('INSERT INTO checkpoints VALUES (?,?,?,?)',
                       (shot['scene'], route, int(tick), shot['title']))
    for frame in frames:
        route, tick = frame['route'], frame['tick']
        shot = plan[route][str(tick)]
        if shot['field'] != frame['field']:
            raise ValueError(f'Wrong map for {route} at {tick}')
        scene, field = shot['scene'], f"M{frame['field']:03}"
        db.execute('INSERT INTO captures VALUES (?,?,?,?,?,?,?)',
                   (route, tick, scene, frame['mode'], *frame['scroll'], frame['brightness']))
        if frame['mode'] not in ('room', 'field') or not frame['brightness']:
            continue
        if frame['mode'] == 'room':
            sx, sy = frame['scroll']
            for x, y, w, h, k in frame['boxes']:
                if not (x < 256 and y < 224 and x+w > 0 and y+h > 0 and 0 <= k < len(names)):
                    continue
                db.execute("""INSERT INTO model_evidence
                    SELECT id,?,?,'matching visible room plan bounds and family',0 FROM objects
                    WHERE scene=? AND (origin='room-plan' OR (origin='chest-table' AND family='chest'))
                    AND model_target=1 AND family=?
                    AND x=? AND y=? AND width=? AND height=?""",
                           (route, tick, field, names[k], x+sx, y+sy, w, h))
        if frame['mode'] == 'field':
            sx, sy = frame['scroll']
            for family, x, y, w, h in frame.get('authored', []):
                if not (x < 256 and y < 224 and x+w > 0 and y+h > 0):
                    continue
                db.execute("""INSERT INTO model_evidence
                    SELECT id,?,?,'visible authored part and exact bounds',0 FROM objects
                    WHERE scene=? AND origin='authored' AND model_target=1 AND family=?
                    AND x=? AND y=? AND width=? AND height=?""",
                           (route, tick, field, family, x+sx, y+sy, w, h))
            for family, px, py in frame.get('market', []):
                # Invert the anchor from village.c. The source rectangle must
                # intersect the matching native view, even on a wider camera.
                if family in ('mug','pot','dish'):
                    if px < sx+256 and px+16 > sx and py < sy+224 and py+16 > sy:
                        db.execute("""INSERT INTO model_evidence
                            SELECT id,?,?,'raised live stock print and exact origin',0 FROM objects
                            WHERE scene=? AND origin='tile-label' AND family=? AND model_target=1
                            AND x=? AND y=? AND width=16 AND height=16""",
                                   (route, tick, field, family, px, py))
                    continue
                if family=='banquet':
                    db.execute("""INSERT INTO model_evidence
                        SELECT id,?,?,'live table centre and complete frame',0 FROM objects
                        WHERE scene=? AND origin='market-plan' AND family='banquet'
                        AND x+width/2=? AND y+(height-16)/2+13=?
                        AND x<? AND x+width>? AND y<? AND y+height>?""",
                               (route,tick,field,px,py,sx+256,sx,sy+224,sy))
                    continue
                if family not in ('market-stall', 'balloon-cart'):
                    continue
                bottom = py + (13 if family == 'market-stall' else 16)
                db.execute("""INSERT INTO model_evidence
                    SELECT id,?,?,'live market model origin and family',0 FROM objects
                    WHERE scene=? AND origin='market-plan' AND family=?
                    AND x+width/2=? AND y+height=? AND x<? AND x+width>? AND y<? AND y+height>?""",
                           (route, tick, field, family, px, bottom, sx+256, sx, sy+224, sy))
        for r in reviews:
            if (r['scene'], r['route'], r['tick']) != (scene, route, tick):
                continue
            row = db.execute('SELECT revision,checks FROM reviews WHERE scene=?', (scene,)).fetchone()
            if row[0] != r['revision'] or json.loads(row[1])['visual_ok'] is not True:
                continue
            ids = list(db.execute('SELECT id FROM objects WHERE scene=? AND family=? AND model_target=1 '
                                  'AND (? IS NULL OR site=?)', (field, r['kind'], r.get('site'), r.get('site'))))
            if len(ids) != 1:
                continue
            obj = ids[0][0]
            db.execute('UPDATE model_evidence SET reviewed=1 WHERE instance=? AND route=? AND tick=?',
                       (obj, route, tick))
            if db.execute('SELECT changes()').fetchone()[0]:
                db.execute("""INSERT INTO observations(scene,instance,property,value,basis,source)
                              VALUES (?,?,'rule',?,'verified',?)""", (scene, obj, r['test'], r['revision']))
