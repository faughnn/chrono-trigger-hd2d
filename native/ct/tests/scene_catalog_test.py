"""Run without a cartridge, a compiler or an installed Beads database."""
from collections import Counter
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import scene_catalog as catalog
import scene_features
import scene_fittings


class ReviewTests(unittest.TestCase):
    def setUp(self):
        self.meta = dict(kind='Field', route='test', revision='local', evidence='frame 1',
                         findings='matched', **catalog.WEIGHTS)
        self.issue = dict(id='sample', status='open', metadata=self.meta)

    def test_scoring_is_not_approval(self):
        self.assertEqual(catalog.assess(self.issue), (100, 'Provisional'))
        self.issue['status'] = 'closed'
        with self.assertRaises(ValueError):
            catalog.assess(self.issue)
        self.meta.update(dict.fromkeys(catalog.CHECKS, True))
        self.meta.update(play=7.5, objects=2.5)
        self.assertEqual(catalog.assess(self.issue), (90, 'Approved'))
        for key in (*catalog.CHECKS, 'route', 'revision', 'evidence', 'findings'):
            old = self.meta.pop(key)
            with self.assertRaises(ValueError):
                catalog.assess(self.issue)
            self.meta[key] = old
        self.meta['objects'] = 0
        with self.assertRaises(ValueError):
            catalog.assess(self.issue)

    def test_partial_and_invalid(self):
        del self.meta['layout']
        self.assertEqual(catalog.assess(self.issue), ('', 'Partial'))
        for value in (15, -1, True, '25'):
            self.meta['layout'] = value
            with self.assertRaises(ValueError):
                catalog.assess(self.issue)
        self.issue['metadata'] = dict(kind='Field')
        self.assertEqual(catalog.assess(self.issue), ('', 'Unscored'))

    def test_exclusion_requires_evidence(self):
        self.issue.update(status='closed', metadata=dict(kind='Field', excluded=True))
        with self.assertRaises(ValueError):
            catalog.assess(self.issue)
        self.issue['metadata']['evidence'] = 'route audit'
        self.assertEqual(catalog.assess(self.issue), ('', 'Excluded'))

    def test_ground_and_labels(self):
        counts, levels = Counter(), set()
        scene_features.ground_features((30, 0, 0, 0, 1, 0, 1, 0, 2, 0, 0, 0), counts, levels)
        self.assertEqual(counts, {'ladder': 1, 'split-priority': 1})
        self.assertEqual(levels, {1})
        self.meta.update(scene='M001', candidates={'side-chair': 2}, observed=['tree'])
        labels = scene_features.labels(self.meta)
        self.assertTrue({'feat-chair', 'tech-props', 'tech-canopy', 'tech-depth-order'} <= labels)

    def test_experiment_checks_follow_the_features(self):
        for feature, expected in [('tent', 'roof-support'), ('telepod', 'roof-support'),
                                  ('bridge', 'scroll-height'), ('gallery-stairs', 'scroll-height'),
                                  ('ferry', 'visible-layers'), ('fade', 'visible-layers')]:
            labels = scene_features.labels(dict(observed=[feature]))
            self.assertIn('tech-' + expected, labels)
        self.assertNotIn('tech-roof-support', scene_features.labels(dict(observed=['railing'])))

    def test_snapshot_round_trip(self):
        issues = [json.loads(line) for line in catalog.SNAPSHOT.read_text(encoding='utf-8').splitlines()]
        rows = catalog.index(issues)
        self.assertEqual(catalog.spreadsheet(rows), catalog.TABLE.read_text(encoding='utf-8'))
        self.assertEqual(catalog.spreadsheet(catalog.impact(rows)), catalog.IMPACT.read_text(encoding='utf-8'))
        items = scene_fittings.inventory(issues)
        self.assertEqual(catalog.spreadsheet(items), catalog.FITTINGS.read_text(encoding='utf-8'))
        by_scene = {row['scene']: row for row in rows}
        for item in items:
            self.assertEqual(by_scene[item['scene']]['bead'], item['bead'])
            self.assertIn(item['feature'], by_scene[item['scene']]['features'].split())
        carts = [r for r in items if r['feature'] == 'balloon-cart']
        self.assertEqual({r['scene'] for r in carts}, {'M005', 'M080', 'M252'})
        self.assertEqual(len({r['site'] for r in carts}), 1)
        for key, count in [('M005', 9), ('M439', 11)]:
            locations = [r for r in items if r['scene'] == key and r['feature'] == 'market-stall']
            self.assertEqual(len(locations), count)
            self.assertTrue({'live-print', 'depth-order', 'roof-support'} <= set(by_scene[key]['techniques'].split()))
        for key in ('M001', 'M399', 'M003'):
            self.assertIn('chair', by_scene[key]['features'].split())
        chairs = [r for r in items if r['feature'] == 'chair' and r['scene'] == 'M001']
        self.assertTrue(any('M003' in r['front_scenes'].split() and 'M003' not in r['scenes'].split()
                            and 'M399' in r['scenes'].split() for r in chairs))
        with self.assertRaises(ValueError):
            catalog.index(issues + [issues[0]])
        with self.assertRaises(ValueError):
            catalog.index([i for i in issues if (i.get('metadata') or {}).get('scene') != 'M004'])


if __name__ == '__main__':
    unittest.main()
