"""Read-only connector for the offline Atlas. It never writes to the tracker."""
import base64
import json
import sqlite3
import struct
import zlib

import metrics


def png(data):
    def chunk(name, payload):
        val = name + payload
        return struct.pack('>I', len(payload)) + val + struct.pack('>I', zlib.crc32(val))
    h, w, c = data.shape
    header = struct.pack('>IIBBBBB', w, h, 8, 6 if c == 4 else 2, 0, 0, 0)
    pixels = zlib.compress(b''.join(b'\0' + row.tobytes() for row in data))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', pixels)
            + chunk(b'IEND', b''))


def store(db, source, samples):
    import numpy as np
    # Prefer the active review's palette. A tile may be painted in other colours.
    for ts, tile, scene in db.execute("""SELECT u.tileset,u.tile,
            coalesce(min(CASE WHEN scope='Pre-Gate' THEN scene END),min(scene))
            FROM tile_usage u JOIN tiles t USING(tileset,tile) JOIN scenes ON id=scene
            WHERE layer=1 AND in_window>0 AND ink>0 GROUP BY u.tileset,u.tile"""):
        art = source.art[ts][tile]
        rgba = np.zeros((16, 16, 4), dtype='uint8')
        rgba[:, :, :3] = source.palette(scene)[art & 127]
        rgba[:, :, 3] = (art > 0) * 255
        db.execute('INSERT INTO artwork VALUES (?,?,?,?)', (ts, tile, scene, png(rgba)))
    for (ts, tile), sites in samples.items():
        for scene, x, y in sites:
            db.execute('INSERT INTO samples VALUES (?,?,?,?,?,?)',
                       (ts, tile, scene, x, y, png(source.crop(scene, x, y))))


def encode(blob):
    return 'data:image/png;base64,' + base64.b64encode(blob).decode('ascii')


def tile_data(db):
    result = {}
    for ts, tile, label, category, ink, proof, icon in db.execute("""
        SELECT tileset,tile,label,category,ink,evidence,png FROM artwork JOIN tiles USING(tileset,tile)
        ORDER BY tileset,tile"""):
        result[ts, tile] = dict(set=ts, id=tile, name=label, category=category, ink=ink,
                                proof=proof, img=encode(icon), maps=[], samples=[])
    for ts, tile, scene in db.execute("""SELECT tileset,tile,scene FROM tile_usage
            WHERE layer=1 AND in_window>0 ORDER BY scene"""):
        if (ts, tile) in result:
            result[ts, tile]['maps'].append(scene)
    for scope, ts, tile, sites, stops, backs, hit, peers, suggested, flags in db.execute(
            'SELECT * FROM tile_patterns ORDER BY scope,tileset,tile'):
        result[ts, tile][scope] = dict(count=sites, stops=stops, backs=backs, hit=hit,
                                       pairs=json.loads(peers), suggested=suggested, flags=flags)
    for ts, tile, scene, x, y, image in db.execute('SELECT * FROM samples ORDER BY scene,y,x'):
        result[ts, tile]['samples'].append([scene, x, y, encode(image)])
    return list(result.values())


def read(path, expected):
    db = sqlite3.connect(path.resolve().as_uri()+'?mode=ro', uri=True)
    try:
        if db.execute('PRAGMA user_version').fetchone()[0] != 2:
            raise ValueError('Rebuild this version of the world database')
        if dict(db.execute('SELECT * FROM metadata'))['catalog'] != expected:
            raise ValueError('The world index is stale. Rebuild it before generating the Atlas.')
        maps = {}
        for scene, era, name in db.execute("""SELECT scene,era,locations.name FROM maps
                JOIN scenes ON scenes.id=scene LEFT JOIN locations ON locations.id=location ORDER BY scene"""):
            maps[scene] = dict(era=era, place=name, exits=[], objects=[])
        for scene, target, kind in db.execute('SELECT * FROM travel ORDER BY target'):
            maps[scene]['exits'].append([target, kind])
        evidence = {}
        for instance, route, tick in db.execute("SELECT instance,route,tick FROM model_evidence ORDER BY reviewed DESC,tick"):
            evidence.setdefault(instance, f'{route} at {tick:,}')
        for row in db.execute("""SELECT scene,site,family,category,material,light,anchor,parent,relation,
                support_basis,modeled,verified,model_target,confidence,rule,variant,id
                FROM objects ORDER BY scene,y,x,id"""):
            maps[row[0]]['objects'].append(dict(zip(
                'site family category material light anchor parent relation basis model verified target confidence rule variant'.split(),
                row[1:-1]), sample=evidence.get(row[-1])))
        return dict(maps=maps, titles=metrics.TITLES, coverage=metrics.summary(db), tiles=tile_data(db),
                    sampled=metrics.sampled_maps(db),
                    gaps={scope: metrics.gaps(db, scope) for scope in ('Pre-Gate','All')})
    finally:
        db.close()
