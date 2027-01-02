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
import present
import relief_study


class AtlasTests(unittest.TestCase):
    def test_plan_covers_active_scope(self):
        plan = media.capture_plan()
        active = media.capture_plan(pre_gate=True)
        self.assertEqual(set(active), {'opening', *present.BRANCHES})
        keys = media.pre_gate_keys()
        self.assertTrue(all(shot['scene'] in keys for route in active.values() for shot in route.values()))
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

    def test_measured_walls_on_raised_floor(self):
        with tempfile.TemporaryDirectory() as tmp:
            plane = Path(tmp)/'1.ppm'
            frame = dict(mode='room', span=56, ceiling=64, rise=48, cap=112)
            grid = np.zeros((224,256,3), dtype='uint8')
            grid[:,:,1] = 64
            grid[0,:,1:] = grid[-1,:,1:] = (64+112,255)

            def save():
                plane.write_bytes(b'P6\n256 224\n255\n' + grid.tobytes())

            save()
            capture.verify_room(frame, plane)
            for key, value in [('mode','field'),('span',0),('span',72),('rise',0)]:
                with self.assertRaises(ValueError):
                    capture.verify_room(dict(frame, **{key:value}), plane)
            grid[-1,0,1] -= 1
            save()
            with self.assertRaises(ValueError):
                capture.verify_room(frame, plane)
            grid[:,:,2] = 0
            save()
            with self.assertRaises(ValueError):
                capture.verify_room(frame, plane)

    def test_restored_frames(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for mode in ('current', 'restored'):
                (root / mode).mkdir()
                for name in ('000000.ppm', '4400.ppm'):
                    (root / mode / name).write_bytes(b'pixels')
            frame = dict(tick=4400, field=2, story=0, scroll=[256,16], dialogue=0, mode='room',
                         brightness=15, layers=[19,4], margins=[0,0], actors=[[147,128,1]])
            trace = [frame], []
            capture.verify_restored(root, trace, trace)
            with self.assertRaisesRegex(ValueError, 'actor'):
                capture.verify_restored(root, trace, ([dict(frame, actors=[])], []))
            for name in ('000000.ppm', '4400.ppm'):
                target = root / 'restored' / name
                target.write_bytes(b'broken')
                with self.assertRaisesRegex(ValueError, '4400'):
                    capture.verify_restored(root, trace, trace)
                target.write_bytes(b'pixels')

    def test_source_mask_order(self):
        # The two low pieces share a pixel. A later piece cannot undo
        # figure selection and the transparent column stays visible.
        sprites = [(11,0,0,0,[1,3],[4,4]), (12,0,0,1,[1],[4]),
                   (1,0,0,2,[1,2,3],[4,4,4]), (9,0,0,3,[4],[4])]
        self.assertEqual(relief_study.earlier_masks(sprites), {1:2})
        self.assertFalse(relief_study.earlier_masks(reversed(sprites)))

    def test_missing_ferry_update(self):
        frames = {tick: 1 + tick % 15 for tick in range(5942, 8557)}
        present.check_ferry_visibility(frames)
        del frames[7720]
        with self.assertRaisesRegex(ValueError, '7720.*M496'):
            present.check_ferry_visibility(frames)

    def test_flip_priority_and_transparency(self):
        art = np.zeros((2,8,8), dtype='uint8')
        art[1,0,0] = 3
        cell = struct.Struct('<HBBBB')
        tile = media.metatiles(cell.pack(1,1,1,1,1) + 3*cell.pack(0,0,0,0,0), art)[0]
        self.assertEqual(tile[7,7], 3*256 + 19)
        self.assertEqual(np.count_nonzero(tile), 1)
        front, back = np.array([258,258,0]), np.array([259,771,259])
        self.assertEqual(media.composite(front,back,np.arange(128)).tolist(), [2,3,3])

    def test_phone_baseline_uses_full_resolution_difference(self):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            store = media.Media(directory)
            # Exercise the selection and counting without an encoder.
            store.store = lambda pixels, options='': (pixels[-1], options)
            store.source = directory
            for i, mode in enumerate(('original', 'previous', 'current')):
                folder = directory / 'cart' / mode
                folder.mkdir(parents=True)
                pixels = np.zeros((600, 800, 3), dtype='uint8')
                pixels[-1, -1] = i
                (folder / '000000.ppm').write_bytes(media.ppm(pixels))
            (folder / '7030.ppm').write_bytes(media.ppm(np.zeros((224, 256, 3), dtype='uint8')))
            frame = dict(field=5, brightness=15, tick=7030, route='cart', index=0, previous=True, mode='field')
            meta = dict(field=5, scene='V005.5', title='Passing the cart')
            row = store.artwork(frame, meta, phone=True)
            self.assertEqual(row['previous_changed'], 1)
            self.assertEqual(row['previous'][0], 1)
            self.assertIn('480x360', row['previous'][1])
            self.assertNotIn('previous', store.artwork(dict(frame, previous=False), meta, phone=True))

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
