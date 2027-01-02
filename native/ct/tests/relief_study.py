#!/usr/bin/env python3
"""Measure alternate scene inferences against the same English controller recordings."""
import argparse
from collections import Counter
import concurrent.futures
import filecmp
import json
from pathlib import Path
import subprocess
import sys

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import atlas_capture as atlas

# Extend the existing pre-Gate plan with passes around both sides of the
# fountain, crowds near the bell, the mask tent entrance and the Telepod.
MARKET = ('opening', 'tent', 'cart', 'gato', 'dance')
EXTRA = {
    'opening': [4430,4440,4800,5855,5900,6480,6575,6630,6700,6770,6800,6860,7220,7400,7600,8200,8410,9200,
                9550,10200,11700,11800,11955,12600,12960,14400,14490,16700,18200,19830,21800,26000],
    'tent': [6660,6750,6840,6910,6950,6980,7002],
    'cart': [7010,7050,7180,7210,7250]
}
# The seven previous model origins serve only as regression expectations.
SITES = {
    5: [(0,304,482), (0,512,482), (1,240,579), (2,696,449)],
    6: [(0,208,64)],
    439: [(1,320,131), (1,592,147)]
}
WINDOWS = {
    'opening': list(range(5900,6321)),
    'ferry': list(range(6800,6911)) + [7100,7400,7900,8250] + list(range(8510,8641))
}


def plan():
    routes = json.loads((atlas.TESTS/'atlas_views.json').read_text())
    return {k: sorted({int(t) for t,v in moments.items() if v['field'] < 496}.union(EXTRA.get(k, [])))
            for k,moments in routes.items() if k != 'guardia'}


def capture(args):
    probe = atlas.TESTS/'relief_probe.c'
    exe = atlas.build(args.build, probe)
    prior = atlas.build(args.previous, probe) if args.previous else None
    if prior and not filecmp.cmp(args.build/'game.dat', args.previous/'game.dat', shallow=False):
        raise ValueError('Mismatched game data')
    transitions = atlas.build(args.build, atlas.TESTS/'transition_probe.c')

    def record(pair):
        route, ticks = pair
        atlas.replay(exe, args.output, route, ticks, 'current')
        if route in MARKET:
            atlas.replay(exe, args.output, route, ticks, 'original')
            if prior:
                atlas.replay(prior, args.output, route, ticks, 'previous')
        print(route, len(ticks), flush=True)

    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(record, plan().items()))
    for route,ticks in WINDOWS.items():
        atlas.replay(transitions, args.output/'world', route, ticks, 'current')


def trace(path, ticks):
    log = (path/'trace.log').read_text().splitlines()
    rows = [json.loads(line[7:]) for line in log if line.startswith('atlas: ')]
    if [r['tick'] for r in rows] != ticks:
        raise ValueError(f'Incomplete trace at {path}')
    return rows, [line for line in log if line.startswith('route: ')]


def read_grid(path):
    with path.open('rb') as f:
        left, top, right, bottom, layout, tileset = map(int, f.readline().split())
        cell = [('front','<u2'),('back','<u2'),('flags','u1'),('pixels','u1',(8,8))]
        w,h = right-left,bottom-top
        cells = np.fromfile(f, dtype=cell, count=w*h).reshape(h,w)
        sprites = []
        for line in f:
            owner,x,y,priority,mask = line.split()
            x,y = int(x),int(y)
            if x <= -16 or y <= -16 or x >= 256 or y >= 224:
                continue
            rows = np.array([int(mask[i:i+4],16) for i in range(0,64,4)])
            v,u = np.nonzero(rows[:,None] & (1 << np.arange(16)))
            visible = (x+u >= 0) & (x+u < 256) & (y+v >= 0) & (y+v < 224)
            if visible.any():
                sprites.append((int(owner),x,y,int(priority),x+u[visible],y+v[visible]))
    return cells, sprites, (left*8,top*8), layout, tileset


def proximity(sprites):
    """Test touching 16-dot pieces, capped at 96 dots, without using object IDs."""
    groups = []
    for i,(_,x,y,*_) in enumerate(sprites):
        joined = [i]
        for group in groups[:]:
            if not any(abs(x-sprites[k][1])<=16 and abs(y-sprites[k][2])<=16 for k in group):
                continue
            points = [sprites[k][1:3] for k in joined+group]
            if any(max(axis)-min(axis)+16 > 96 for axis in zip(*points)):
                continue
            joined.extend(group)
            groups.remove(group)
        groups.append(joined)
    return groups


def earlier_masks(sprites):
    """Count the source pixels hidden by an earlier low-priority piece per figure."""
    covered = set()
    hidden = Counter()
    for owner, _, _, priority, x, y in sprites:
        dots = set(zip(x, y))
        if priority < 2:
            covered.update(dots)
        elif overlap := dots & covered:
            hidden[owner] += len(overlap)
    return hidden


def measurements(cells, sprites, origin, scroll):
    rank = cells['pixels']
    high = rank.max(axis=(2,3)) >= 3
    solid = ((cells['flags'] & 7) == 0) & ((cells['flags'] & 24) == 0)
    supported = solid & high
    # Retain a continuous overhang above passable terrain only if its
    # northern end meets a solid cell. Never wrap to the opposite edge.
    # Exclude ambiguous storeys, openings and caps from passable samples.
    canopy = high & np.isin(cells['flags'], (1,2))
    attached = np.zeros_like(high)
    ink = rank.any(axis=(2,3))
    for j in range(1,len(high)):
        attached[j] = canopy[j] & ((solid[j-1] & ink[j-1]) | attached[j-1])
    # Deliberately broad detector before requiring both printed edges.
    runs = np.logical_and.reduce([supported[i:len(high)-4+i] for i in range(5)])
    ends = runs[:-1] & ~high[5:]
    counts = Counter(tested=0, opaque=0, cell=0, walk=0, north=0, pair_ends=int((ends[:,1:] & ends[:,:-1]).sum()))
    masks = earlier_masks(sprites)
    counts.update(masked_figures=len(masks), masked_dots=sum(masks.values()))
    groups = proximity(sprites)
    counts.update(pieces=len(sprites), groups=len(groups), owners=len({s[0] for s in sprites}))
    counts['merged'] = sum(len({sprites[i][0] for i in group})>1 for group in groups)
    counts['mixed'] = sum(len({sprites[i][3] for i in group})>1 for group in groups)
    for _,_,_,priority,u,v in sprites:
        if priority != 2:
            continue
        x,y = u+scroll[0]-origin[0],v+scroll[1]-origin[1]
        ok = (x>=0)&(x<high.shape[1]*8)&(y>=0)&(y<high.shape[0]*8)
        x,y = x[ok],y[ok]
        j,i = y//8,x//8
        mask = rank[j,i,y%8,x%8] >= 3
        counts.update(tested=len(x), opaque=int(mask.sum()), cell=int(high[j,i].sum()),
                      walk=int((mask & canopy[j,i]).sum()), north=int((mask & attached[j,i]).sum()))
    return counts


def inn_overlap(folder, frames):
    # Compare identical points in map space as the camera moves between
    # floors. Screen coordinates churn even when the stair has not changed.
    results = []
    for a,b in zip(frames, frames[1:]):
        left,top = map(max, zip(a['scroll'],b['scroll']))
        right,bottom = map(min, zip(a['scroll'],b['scroll']))
        width,height = right+256-left,bottom+224-top
        if width <= 0 or height <= 0:
            raise ValueError('Missing shared inn view')
        def crop(frame):
            x,y = frame['scroll']
            plane = np.fromfile(folder/f"{frame['tick']}.ppm", dtype='u1', offset=15).reshape(224,256,3)
            return plane[top-y:top-y+height,left-x:left-x+width,1]
        old,new = crop(a),crop(b)
        results.append(dict(start=a['tick'],end=b['tick'],samples=old.size,
                            changed=int(np.count_nonzero(old != new))))
    return results


def summarize(output, previous, detector):
    detections = {}
    rows, walls, diffs, fades, inn = [], {}, {}, {}, []
    for route,ticks in plan().items():
        folder = output/route/'current'
        current = trace(folder,ticks)
        if route == 'truce-inn':
            inn = inn_overlap(folder, current[0])
        if route in MARKET:
            atlas.verify(current, trace(folder.parent/'original',ticks))
            if previous:
                before = folder.parent/'previous'
                atlas.verify(current, trace(before,ticks))
                diffs[route] = [t for i,t in enumerate(ticks) if not filecmp.cmp(
                    before/f'{i:06}.ppm', folder/f'{i:06}.ppm', shallow=False)]
        for index, frame in enumerate(current[0]):
            tick, field = frame['tick'],frame['field']
            cells, sprites, origin, layout, ts = read_grid(folder/f'{tick}.grid')
            c = measurements(cells, sprites, origin, frame['scroll'])
            if field in SITES:
                sites = subprocess.check_output([detector, str(field), folder/f'{tick}.grid'], text=True)
                detected = sorted(tuple(map(int, line.split())) for line in sites.splitlines())
                if detected != SITES[field]:
                    raise ValueError(f'Check roofs at {route} {tick}: {detected}')
                detections[field] = detected
            rows.append(dict(route=route,tick=tick,field=field,layout=layout,index=index,**c))
            if ts in (2,38) and frame['span'] and field not in walls:
                # Best case for a fixed cap: give it the measured span first.
                span = frame['span']
                walls[field] = dict(layout=layout,span=span,cap=frame['cap'],capped=min(span,48),
                                    lip=min((span+15)//16,3)*16-6)
    # Check the ordered source overlap independently of the final image.
    # Any change warrants a new visual inspection of the wake sequence.
    for tick, expected in [(3570,272),(4270,272),(4400,198),(4430,55),(4440,0)]:
        row = next(r for r in rows if r['route']=='opening' and r['tick']==tick)
        if row['masked_dots'] != expected:
            raise ValueError(f'Check the blanket mask at {tick}')
    for route,ticks in WINDOWS.items():
        folder = output/'world'/route/'current'
        frames,_ = trace(folder,ticks)
        states = [list(map(int,line.split()[1:])) for line in (folder/'trace.log').read_text().splitlines()
                  if line.startswith('transition: ')]
        if [s[0] for s in states] != ticks:
            raise ValueError('Incomplete transition data')
        visible = [(f,t,control) for f,(t,on,layers,control) in zip(frames,states) if on and layers]
        fades[route] = dict(sampled=len(ticks),visible=len(visible),
                            brightness=sorted({f['brightness'] for f,t,c in visible}),
                            without_input=sum(not c for f,t,c in visible),
                            fallbacks=[t for f,t,c in visible if f['mode']!='world'])
    totals = Counter()
    for r in rows:
        totals.update({k:v for k,v in r.items() if k not in ('field','layout','route','index','tick')})
    return dict(frames=len(rows),fields=len({r['field'] for r in rows}),totals=totals,
                walls=walls,inn=inn,roofs=detections,transitions=fades,changed=diffs,rows=rows)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--build', type=Path, help='record fresh evidence from a Linux Vulkan build')
    parser.add_argument('--previous', type=Path, help='compatible pre-change build for market comparisons')
    parser.add_argument('--engine', type=Path, default=atlas.ROOT/'build/nativeshvc')
    parser.add_argument('--jobs', type=int, default=2)
    args = parser.parse_args()
    if args.build:
        capture(args)
    detector = (args.output/'roof-survey').resolve()
    subprocess.run(['cc','-std=c11','-O2','-ffunction-sections','-fdata-sections',
                    '-I',atlas.ROOT/'native/ct/src','-I',args.engine/'include',atlas.TESTS/'roof_survey.c',
                    '-Wl,--gc-sections','-lm','-o',detector],check=True)
    report = summarize(args.output, bool(args.previous), detector)
    (args.output/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(report['frames'], 'frames,', report['fields'], 'fields')
    print(report['totals'], report['transitions'], report['changed'])
    if any(r['changed'] for r in report['inn']):
        raise SystemExit('Support height changed at matching inn coordinates')
    if any(v['fallbacks'] or v['brightness'] != list(range(1,16)) for v in report['transitions'].values()):
        raise SystemExit('Check missing world frames')
