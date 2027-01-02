"""Audit previous repeat leads against a rebuilt Atlas without changing either database."""
import argparse
import csv
from pathlib import Path
import sqlite3
import sys


def report(before, after, scope):
    def readonly(path):
        return path.resolve().as_uri() + '?mode=ro'

    db = sqlite3.connect(readonly(after), uri=True)
    try:
        db.execute('ATTACH DATABASE ? AS prior', (readonly(before),))
        source = db.execute("""SELECT value FROM main.metadata WHERE key='source'
                              INTERSECT SELECT value FROM prior.metadata WHERE key='source'""").fetchone()
        if not source:
            raise ValueError('Compare builds from the same converted game')
        # Start from every old site, including those now inside a fitting or
        # absent from the repeat scan. A missing label stays unresolved.
        yield from db.execute("""
            WITH sites AS (
                SELECT tileset,tile,site,x,y,min(scene) AS scene FROM prior.leads
                WHERE scope=? GROUP BY tileset,tile,site,x,y
            )
            SELECT s.tileset,s.tile,s.site,s.scene,t.label,t.category,t.evidence,
                   group_concat(DISTINCT o.family)
            FROM sites s LEFT JOIN main.tiles t USING(tileset,tile)
            LEFT JOIN main.objects o ON o.scene=s.scene
                AND 16*s.x>=o.x AND 16*s.x<o.x+o.width
                AND 16*s.y>=o.y AND 16*s.y<o.y+o.height
            GROUP BY s.tileset,s.tile,s.site,s.scene ORDER BY 1,2,3
        """, (scope,))
    finally:
        db.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('--scope', choices=['Pre-Gate', 'All'], default='Pre-Gate')
    args = parser.parse_args()
    writer = csv.writer(sys.stdout)
    writer.writerow(['tileset','tile','site','example_map','label','category','evidence','overlapping_families'])
    writer.writerows(report(args.before, args.after, args.scope))
