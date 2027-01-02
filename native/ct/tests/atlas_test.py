"""Check the replay contracts and synthetic media without converted game data."""
import csv
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import atlas_capture as capture
import atlas_media as media
import scene_catalog
import wall_72


class AtlasTests(unittest.TestCase):
    def test_plan_covers_active_scope(self):
        plan = json.loads(media.PLAN.read_text())
        with scene_catalog.TABLE.open(encoding='utf-8', newline='') as stream:
            rows = {r['scene']: r for r in csv.DictReader(stream)}
        covered = set()
        for route, shots in plan.items():
            for tick, shot in shots.items():
                self.assertGreater(int(tick), 0)
                key = shot['scene']
                self.assertEqual(int(rows[key]['field']), shot['field'], (route, tick, key))
                covered.update((key, f"M{shot['field']:03}"))
        self.assertFalse([k for k,r in rows.items() if r['scope']=='Pre-Gate' and k not in covered])

    def test_reject_state_and_trace_drift(self):
        frame = dict(tick=100, field=1, scroll=[0,0], story=1, brightness=15, dialogue=0,
                     layers=[19,4], margins=[0,0])
        base = [frame], ['route: 1 1 100']
        capture.verify(base, ([dict(frame, mode='room')], base[1]))
        for key in frame:
            with self.assertRaises(ValueError, msg=key):
                capture.verify(base, ([dict(frame, **{key:None})], base[1]))
        with self.assertRaises(ValueError):
            capture.verify(base, (base[0], []))
        with self.assertRaises(ValueError):
            capture.verify(base, ([], base[1]))

    def test_wall_trial_preserves_floor_and_mask(self):
        wall_72.routes()  # every residential field must have a recorded view
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)

            def save(mode, image):
                folder = root/mode
                folder.mkdir(exist_ok=True)
                (folder/'1.ppm').write_bytes(b'P6\n256 224\n255\n' + image.tobytes())

            grid = np.zeros((224,256,3), dtype='uint8')
            grid[:,:,1] = 64
            grid[0,:,1:] = (64+56,255)
            save('current', grid)
            grid[0,:,1] = 64+72
            save('fixed72', grid)
            self.assertEqual(wall_72.check_planes(root, 1, 56, 72), 256)
            for y,channel in ((0,1),(0,2),(1,1),(1,0)):
                wrong = grid.copy()
                wrong[y,0,channel] ^= 1
                save('fixed72', wrong)
                with self.assertRaises(ValueError):
                    wall_72.check_planes(root, 1, 56, 72)

    def test_flip_priority_and_transparency(self):
        art = np.zeros((2,8,8), dtype='uint8')
        art[1,0,0] = 3
        cell = struct.Struct('<HBBBB')
        tile = media.metatiles(cell.pack(1,1,1,1,1) + 3*cell.pack(0,0,0,0,0), art)[0]
        self.assertEqual(tile[7,7], 3*256 + 19)
        self.assertEqual(np.count_nonzero(tile), 1)
        front, back = np.array([258,258,0]), np.array([259,771,259])
        self.assertEqual(media.composite(front,back,np.arange(128)).tolist(), [2,3,3])

    def test_missing_frame_or_image(self):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            (directory/'frames.json').write_text('[]')
            with self.assertRaises(ValueError):
                media.Media(directory).captured(directory, {'opening':{'1':{}}})
            (directory/'index.json').write_text(json.dumps(dict(maps={},icons={'a':'missing.webp'},frames=[])))
            with self.assertRaises(ValueError):
                media.attach(directory)
            with self.assertRaises(ValueError):
                media.Media(directory).artwork(dict(field=1,brightness=0),dict(field=1,scene='M001'))


if __name__ == '__main__':
    unittest.main()
