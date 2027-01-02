"""Small graph tests need no game files. Set WORLD_DB to check a local full build too."""
import os
from pathlib import Path
import sqlite3
import unittest

import build
import catalog
import discovery
import metrics
from chrono.source import closed
from chrono import rules


class WorldTest(unittest.TestCase):
    def setUp(self):
        self.db = sqlite3.connect(':memory:')
        self.addCleanup(self.db.close)
        self.db.executescript(Path(__file__).with_name('schema.sql').read_text())
        self.db.executescript("""
            INSERT INTO scenes VALUES ('M001','Room','Field','Pre-Gate',NULL,NULL,'ct-room');
            INSERT INTO scenes VALUES ('M002','Copy','Field','Later',NULL,NULL,'ct-copy');
            INSERT INTO scenes VALUES ('V001.1','Test','View','Pre-Gate','M001',NULL,'ct-test');
            INSERT INTO reviews SELECT id,'Provisional',92.5,'{}','{"visual_ok":true}','r1','','' FROM scenes;
            INSERT INTO maps SELECT id,'7',0,1,'','' FROM scenes WHERE kind='Field';
            INSERT INTO categories VALUES ('container');
            INSERT INTO tilesets VALUES ('F1','field'),('F2','field');
            INSERT INTO object_types VALUES ('jar','container',NULL,1,NULL);
            INSERT INTO conversion_rules VALUES ('room-plan','mesh','box');
            INSERT INTO object_variants VALUES ('v','jar','F1','a','room-plan');
            INSERT INTO instances SELECT scene,scene,'v','site',32,16,16,16,'','room-plan','inferred' FROM maps;
        """)

    def test_graph(self):
        self.db.execute("INSERT INTO relationships VALUES ('M001','M001','on','floor',NULL,'family')")
        for parent in ('M001', 'M002', 'missing'):
            with self.assertRaises(sqlite3.IntegrityError):
                self.db.execute("INSERT INTO relationships VALUES ('M002','M002','on',NULL,?,'test')", (parent,))
        self.db.executescript("""
            DELETE FROM relationships;
            INSERT INTO instances VALUES ('next','M001','v','s2',32,16,16,16,'','test','inferred');
            INSERT INTO relationships VALUES ('M001','M001','on',NULL,'next','test');
            INSERT INTO relationships VALUES ('M001','next','on',NULL,'M001','test');
        """)
        with self.assertRaisesRegex(ValueError, 'cycle'):
            catalog.validate(self.db)

    def test_stall_or_unresolved(self):
        pot = dict(origin='tile-label', feature='pot', x=16, y=32)
        stand = dict(id='counter', x=0, y=0, width=32, height=64, feature='market-stall')
        self.assertEqual(rules.support(pot,[pot,stand],{})[2], 'counter')
        self.assertEqual(rules.support(pot,[pot],{})[1], 'floor')
        self.assertIsNone(rules.support(dict(pot, feature='mug'),[],{}))
        self.assertIsNone(rules.support(dict(pot, y=48),[stand],{}))
        self.assertIsNone(rules.support(pot,[stand, stand],{}))

    def test_scan(self):
        self.assertTrue(discovery.inspect(200, set(), 3, 3, {7,8}, 2))
        for args in [(256,set(),3,3,{7,8},2), (125,{'door'},3,3,{7,8},2),
                     (125,set(),3,2,{7,8},2), (125,set(),3,3,{7},2), (125,set(),3,3,{7,8},1)]:
            self.assertFalse(discovery.inspect(*args))
        kind = (1,0,0,0,0,0,1,0,0,0,0,0)
        self.assertTrue(closed(kind))
        self.assertFalse(closed((2,)+kind[1:]))

    def test_pair_requires_common_view(self):
        key, peer = ('F0',1), ('F0',2)
        sites = [('map',0,0),('map',3,5)]
        mates = [('map',1,0),('map',4,5)]
        pos = {p:(key,{'A'}) for p in sites}
        pos.update({p:(peer,{'A','B'}) for p in mates})
        self.assertEqual(discovery.partners(key, sites, pos, {peer:mates}), [(2,1,0)])
        pos[mates[0]] = (peer,{'B'})
        self.assertFalse(discovery.partners(key, sites, pos, {peer:mates}))

    def test_public_scopes(self):
        plan = build.media.capture_plan()
        opening = build.media.capture_plan(pre_gate=True)
        def frames(shots):
            return [dict(route=r,tick=int(t),field=s['field'],market=[],authored=[],brightness=15)
                    for r, group in shots.items() for t, s in group.items()]
        self.assertEqual(build.publication_scopes(plan, frames(opening)), ('Pre-Gate',))
        all_frames = frames(plan)
        self.assertEqual(build.publication_scopes(plan, all_frames), ('Pre-Gate','All'))
        with self.assertRaisesRegex(ValueError, 'complete'):
            build.publication_scopes(plan, frames(opening)[1:])
        later = next(f for f in all_frames if str(f['tick']) not in opening.get(f['route'], {}))
        del later['authored']
        with self.assertRaisesRegex(ValueError, 'current probes'):
            build.publication_scopes(plan, all_frames)

    def test_authored_and_windows(self):
        self.db.execute("UPDATE instances SET origin='authored'")
        plan = {'r':{str(t):dict(title='view',scene='V001.1',field=1) for t in range(1,7)}}
        part = ['jar',16,16,16,16]
        frame = dict(route='r',field=1,brightness=15,mode='field',scroll=[16,0],authored=[part])
        self.assertEqual(metrics.gaps(self.db,'All')['unseen'], {'jar':1})
        rules.evidence(self.db, plan, [dict(frame,tick=1,scroll=[48,0],authored=[['jar',-16,16,16,16]]),
                                      dict(frame,tick=2,brightness=0)], [], [])
        self.assertEqual(metrics.gaps(self.db,'All')['outside'], {'jar':1})
        # Continue on new routes so captures are independent.
        for n, change in enumerate([{'authored':[]},{'scroll':[15,0]},
                                    {'authored':[['cup',16,16,16,16]]},{}], start=3):
            route = str(n)
            rules.evidence(self.db, {route:{route:plan['r'][route]}},
                           [dict(frame,route=route,tick=n,**change)], [], [])
            if n<6:
                self.assertEqual(metrics.gaps(self.db,'Pre-Gate')['inside'], {'jar':1})
        self.assertEqual(self.db.execute('SELECT tick FROM model_evidence').fetchall(), [(6,)])
        self.assertFalse(metrics.gaps(self.db,'All')['inside'])
        self.assertEqual(metrics.gaps(self.db,'All')['support'], {'jar':1})
        self.assertEqual(metrics.sampled_maps(self.db), {'Pre-Gate':1, 'All':1})

    def test_evidence_and_counting(self):
        for ts in ['F1', 'F2']:
            self.db.execute('INSERT INTO tiles VALUES (?,1,"",10,0,0,?,NULL,NULL)',
                            (ts, 'jar' if ts=='F1' else None))
        self.db.executescript("""
            INSERT INTO tile_usage VALUES ('M001',1,'F1',1,6,6),('M002',1,'F2',1,1,1);
        """)
        plan = {'r':{str(t):dict(title='view',scene='V001.1',field=1) for t in range(1,6)}}
        frame = dict(route='r',field=1,brightness=15,mode='room',scroll=[16,0],boxes=[[16,16,16,16,0]])
        frames = [dict(frame,tick=1), dict(frame,tick=2,mode='original'),
                  dict(frame,tick=3,scroll=[15,0]), dict(frame,tick=4,brightness=0), dict(frame,tick=5)]
        reviews = [dict(scene='V001.1',kind='jar',tick=1,route='r',test='evidence',revision='stale')]
        rules.evidence(self.db, plan, frames, reviews, ['jar'])
        self.assertEqual(self.db.execute('SELECT count(*) FROM model_evidence').fetchone()[0], 2)
        metrics.measure(self.db)
        data = metrics.summary(self.db)
        self.assertEqual(data['All']['tiles'], [1,2])
        self.assertEqual(data['All']['identified'], [1,1])
        self.assertEqual(data['Pre-Gate']['models'], [1,1])
        self.assertEqual(data['M002']['models'], [0,1])
        self.assertEqual(data['All']['rules'], [0,1])
        self.assertEqual(data['All']['approved'], [0,2])
        self.assertEqual(data['M002']['views'], [0,0])


@unittest.skipUnless(os.getenv('WORLD_DB'), 'requires the locally generated DB')
class IntegrationTest(unittest.TestCase):
    def test_whole_database(self):
        db = sqlite3.connect(Path(os.environ['WORLD_DB']).resolve().as_uri()+'?mode=ro', uri=True)
        self.addCleanup(db.close)
        catalog.validate(db)
        self.assertEqual(db.execute('PRAGMA integrity_check').fetchone(), ('ok',))
        self.assertEqual(db.execute('SELECT count(*) FROM maps').fetchone(), (504,))
        self.assertEqual(db.execute('SELECT count(*) FROM tile_occurrences').fetchone(),
                         db.execute('SELECT sum(placements) FROM tile_usage').fetchone())
        self.assertEqual(db.execute("""SELECT count(*) FROM (
            SELECT DISTINCT tileset,tile FROM tile_usage WHERE tileset LIKE 'F%')""").fetchone(), (18000,))
        self.assertEqual(db.execute("""SELECT sites,blocked,backgrounds,suggested FROM tile_patterns
            WHERE scope='Pre-Gate' AND tileset='F0' AND tile=401""").fetchone(), (12,12,9,1))
        pots = list(db.execute("""SELECT scene,anchor,parent,modeled FROM objects WHERE
            family='pot' AND scene IN ('M005','M439')"""))
        self.assertEqual(len(pots),12)
        self.assertEqual(sum(r[1]=='floor' for r in pots),11)
        self.assertEqual(sum(bool(r[2]) and r[2].endswith('/market-stall') for r in pots),1)
        self.assertFalse(any(r[3] for r in pots))
        self.assertEqual(db.execute("""SELECT count(*) FROM tiles WHERE tile=401
            AND tileset!='F0' AND label='Brown pot'""").fetchone(),(0,))
        values = metrics.summary(db)
        self.assertEqual(values['Pre-Gate']['tiles'][1],1132)
        self.assertEqual(values['Pre-Gate']['approved'][1],31)
        self.assertEqual(values['Pre-Gate']['identified'][0],
                         db.execute("""SELECT count(*) FROM (SELECT DISTINCT site,family FROM objects
                         JOIN scenes ON objects.scene=scenes.id WHERE scope='Pre-Gate')""").fetchone()[0])
        for scope in ('Pre-Gate','All'):
            gaps = metrics.gaps(db, scope)
            for key, names in [('support', ('support',)), ('models', ('unseen','inside','outside'))]:
                n,d = values[scope][key]
                self.assertEqual(sum(sum(gaps[k].values()) for k in names), d-n)
        if db.execute('SELECT count(*) FROM captures').fetchone()[0] >= 52:
            self.assertTrue(db.execute("""SELECT count(*) FROM objects WHERE
                scene='M005' AND family='balloon-cart' AND modeled=1""").fetchone()[0])


if __name__ == '__main__':
    unittest.main()
