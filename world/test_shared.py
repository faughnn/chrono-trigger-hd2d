"""Public checks use only Python's standard library. Optional tests compare local restores."""
from contextlib import closing
import json
import os
from pathlib import Path
import sqlite3
import sys
import tempfile
import unittest

import export
import shared

sys.path.insert(0, str(shared.HERE.parent / 'tools/common'))
import filing


class PublicTest(unittest.TestCase):
    def test_published_index(self):
        shared.check(shared.INDEX)
        index = export.read(shared.INDEX, shared.fingerprint())
        self.assertEqual(len(index['maps']), 504)
        self.assertFalse(index['illustrated'])
        self.assertFalse(any(t['img'] or t['samples'] for t in index['tiles']))
        self.assertEqual(len(index['tiles']), index['coverage']['All']['tiles'][1])
        for name in ('coverage.json', 'full-game-coverage.json'):
            report = json.loads((shared.HERE.parent/'docs/ct'/name).read_text())
            self.assertEqual(index['coverage'][report['scope']], report['counts'])
            self.assertEqual(index['sampled'][report['scope']], report['sampled_maps'])

    def test_filing_checks_only_the_exact_public_path_and_supplied_bytes(self):
        data = shared.INDEX.read_bytes()
        self.assertFalse(filing.check('world/atlas.sqlite', data, True))
        self.assertTrue(filing.check('world/other.sqlite', data, True))
        self.assertTrue(filing.check('world/atlas.sqlite', b'bad database', False))
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / 'illustrated.sqlite'
            with closing(sqlite3.connect(source)) as db:
                db.executescript(shared.SCHEMA + shared.PRIVATE)
            self.assertTrue(filing.check('world/atlas.sqlite', source.read_bytes(), False))

    def test_fresh_export_excludes_private_data(self):
        with tempfile.TemporaryDirectory() as folder:
            source, out = (Path(folder)/f'{key}.sqlite' for key in ('local', 'public'))
            with closing(sqlite3.connect(source)) as db:
                db.executescript(shared.SCHEMA + shared.PRIVATE)
                db.execute("INSERT INTO metadata VALUES ('catalog','demo')")
                db.execute("CREATE TABLE other_private_data (pixels BLOB)")
                db.execute("INSERT INTO other_private_data VALUES (?)", (b'private image' * 4096,))
                db.commit()
            with self.assertRaisesRegex(ValueError, 'public Atlas schema'):
                shared.check(source)
            shared.publish(source, out)
            data = out.read_bytes()
            self.assertNotIn(b'private image', data)
            with closing(sqlite3.connect(out)) as db:
                self.assertEqual(db.execute('SELECT value FROM metadata').fetchone(), ('demo',))
                self.assertFalse({'artwork', 'samples', 'cells', 'ground_types'} & set(shared.tables(db)))
            shared.publish(source, out)
            self.assertEqual(data, out.read_bytes())

    def test_refuse_binary_or_embedded_images_in_text_columns(self):
        with tempfile.TemporaryDirectory() as folder:
            source, out = (Path(folder)/f'{key}.sqlite' for key in ('local', 'public'))
            out.write_bytes(b'last good export')
            with closing(sqlite3.connect(source)) as db:
                db.executescript(shared.SCHEMA)
                for value in (b'opaque', 'data:image/png;base64,test'):
                    db.execute("INSERT OR REPLACE INTO metadata VALUES ('field',?)", (value,))
                    db.commit()
                    with self.assertRaises(ValueError):
                        shared.publish(source, out)
                    self.assertEqual(out.read_bytes(), b'last good export')


@unittest.skipUnless(os.getenv('ATLAS_LOCAL'), 'set ATLAS_LOCAL to the output of local.py')
class RestoreTest(unittest.TestCase):
    def test_rebuilt_data(self):
        path = Path(os.environ['ATLAS_LOCAL']).resolve()
        with closing(sqlite3.connect(path.as_uri()+'?mode=ro', uri=True)) as db:
            self.assertEqual(db.execute('PRAGMA integrity_check').fetchall(), [('ok',)])
            self.assertFalse(db.execute('PRAGMA foreign_key_check').fetchall())
            # Every metadata row, including replay observations, survives a restore.
            with closing(sqlite3.connect(':memory:')) as reference:
                reference.executescript(shared.SCHEMA)
                db.execute('ATTACH ? AS published', (shared.INDEX.as_uri()+'?mode=ro',))
                for name in shared.tables(reference):
                    self.compare(db, f'SELECT * FROM main.{name}', f'SELECT * FROM published.{name}')
            self.compare(db, 'SELECT * FROM sample_sites', 'SELECT tileset,tile,scene,x,y FROM samples')
            us = os.getenv('ATLAS_VERSION') == 'us'
            artwork = "SELECT tileset,tile FROM tile_patterns WHERE scope='All'"
            cells = 'SELECT scene,layer,tile,placements FROM tile_usage'
            self.compare(db, artwork + (" AND tileset!='F54'" if us else ''), 'SELECT tileset,tile FROM artwork')
            self.compare(db, cells + (" WHERE scene!='M088'" if us else ''),
                         'SELECT scene,layer,tile,count(*) FROM tile_occurrences GROUP BY scene,layer,tile')
            if os.getenv('ATLAS_REFERENCE'):
                orig = Path(os.environ['ATLAS_REFERENCE']).resolve()
                db.execute('ATTACH ? AS orig', (orig.as_uri()+'?mode=ro',))
                for name, skip in [('artwork', "tileset!='F54'"), ('samples','1'), ('ground_types','1'),
                                   ('cells', "plane NOT IN ('L30.1','L30.2')")]:
                    self.compare(db, f'SELECT * FROM main.{name}',
                                 f'SELECT * FROM orig.{name}' + (f' WHERE {skip}' if us else ''))

    def compare(self, db, a, b):
        for left, right in ((a, b), (b, a)):
            self.assertIsNone(db.execute(f'{left} EXCEPT {right} LIMIT 1').fetchone(), left)


if __name__ == '__main__':
    unittest.main()
