"""Reproduce the public progress graphics from aggregate counts, without game files."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import random

import metrics

DOCS = Path(__file__).resolve().parents[1] / 'docs/ct'
# Preserve the opening URLs and machine-readable scope for existing consumers.
REPORTS = {
    'Pre-Gate': ('Before the First Time Jump', 'coverage.json', 'conversion-progress.png'),
    'All': ('Full Game', 'full-game-coverage.json', 'full-game-progress.png'),
}


def percent(n, d):
    return f'{100*n/d:.1f}%' if d else 'N/A'


def render(scope, values, sampled):
    from PIL import Image, ImageDraw, ImageFont
    if set(values) != set(metrics.TITLES) or any(not 0 <= n <= d for n,d in values.values()):
        raise ValueError('Invalid progress snapshot')
    if not 0 <= sampled <= values['approved'][1]:
        raise ValueError('Invalid sampled map count')
    title = REPORTS[scope][0]
    full = scope == 'All'
    # A private, seeded pixel landscape keeps the public chart free of game art.
    rng = random.Random(12)
    ink, ivory, gold, mint = '#0d1925', '#f7f5eb', '#ffcf83', '#79e2c7'
    image = Image.new('RGB', (1080, 1392), ink)
    d = ImageDraw.Draw(image)
    def rect(x, y, w, h, color):
        d.rectangle((x, y, x+w-1, y+h-1), fill=color)

    def label(x, y, text, size, color, face='Sans', right=False):
        font = ImageFont.truetype(f'DejaVu{face}.ttf', size)
        d.text((x, y), text, fill=color, font=font, anchor='rt' if right else 'lt')

    sky = (('#201d3e','#322950','#533565','#854673','#b76271','#e59073') if full else
           ('#13223d','#182d48','#203d55','#2a505f','#35676e','#548789'))
    for i, color in enumerate(sky):
        rect(0, i*44, 1080, 44, color)
    for _ in range(63):
        x, y = rng.randrange(180)*6, rng.randrange(34)*6
        if x>760 or y>135 or y<18:
            rect(x,y,4,4,'#80a8b7')
    for x, y in ((800,42),(873,123),(1026,84),(695,164),(318,154)):
        rect(x-6,y,16,4,ivory)
        rect(x,y-6,4,16,ivory)
    for j in range(-9,10):
        half = int((91-j*j)**.5)
        rect(922-half*6,84+j*6,12*half,6,gold if j>2 else '#fff1be')
    for x,y,w in [(837,119,63),(872,113,84),(954,94,108),(988,88,36)]:
        rect(x,y,w,6,'#b67e9b' if full else '#67909c')
    for offset, level, color in [(11,185,'#633d64' if full else '#245260'),
                                 (32,209,'#362d4e' if full else '#193946'),(40,239,ink)]:
        for i in range(180):
            height = level-abs((i+offset)%55-27)*2 + rng.choice([-3,0,3])
            rect(i*6,height,6,268-height,color)
    for i in range(0,1080,24):
        x=i+rng.randrange(0,4)*4
        y=rng.randrange(38,44)*5
        rect(x-12,y,32,55,ink)
        for j in range(4):
            rect(x-j*4,y-16+j*4,8+j*8,4,ink)
        if rng.randrange(3):
            rect(x,y+3,4,6,gold)
    for x, y in [(760,160),(816,135),(872,166)]:
        rect(x-17,y,36,110,ink)
        for j in range(8):
            rect(x-3*j,y-48+6*j,4+6*j,6,ink)
        for j in range(2):
            for k in (-8,4):
                rect(x+k,y+j*23+6,5,10,gold)
    label(51,34,'CHRONO TRIGGER   /   HD-2D',26,gold,'SansMono-Bold')
    label(47,83,title,68 if full else 49,ivory,'Serif')
    era = 'ALL ERAS' if full else '1000 AD'
    label(51,273,f"{era}    /    {sampled} OF {values['approved'][1]} MAPS SAMPLED IN REPLAYS",
          25,mint,'SansMono-Bold')
    rect(50,318,980,2,'#304654')
    for idx, (key, title) in enumerate(metrics.TITLES.items()):
        n, total = values[key]
        y=350+idx*121
        color=mint if idx<4 else gold
        label(51,y,title,33,ivory,'Sans-Bold')
        label(1028,y-2,percent(n,total),39,color,'SansMono-Bold',True)
        label(51,y+52,f'{n:,} of {total:,}' if total else 'No entries',25,'#b3c9d6','SansMono')
        rect(327,y+57,701,13,'#273d4c')
        if n:
            rect(327,y+57,max(2,round(701*n/total)),13,color)
    rect(50,1196,980,2,'#304654')
    left = {key: d-n for key,(n,d) in values.items()}
    label(50,1234,f"{left['identified']:,} unnamed leads   /   {left['tiles']:,} unlabelled tiles",31,gold,'Sans-Bold')
    label(51,1295,'Each measure has its own scope. Support links include inferences.',25,'#c0d0dc')
    label(51,1342,'github.com/faughnn/chrono-trigger-hd2d',24,mint,'SansMono')
    out = BytesIO()
    image.save(out, format='PNG')
    return out.getvalue()


def publish(scope, values, sampled, directory):
    title, stats, chart = REPORTS[scope]
    snapshot = dict(scope=scope, title=title, counts=values, sampled_maps=sampled)
    image = render(scope, values, sampled)
    (directory/stats).write_text(json.dumps(snapshot, indent=2, sort_keys=True)+'\n')
    (directory/chart).write_bytes(image)


def regenerate(directory, check):
    for scope, (title, stats, chart) in REPORTS.items():
        snapshot = json.loads((directory/stats).read_text())
        if snapshot['scope'] != scope or snapshot['title'] != title:
            raise ValueError(f'Wrong coverage scope in {stats}')
        png = render(scope, snapshot['counts'], snapshot['sampled_maps'])
        if check:
            if png != (directory/chart).read_bytes():
                raise SystemExit(f'{chart} does not match {stats} in this environment')
        else:
            (directory/chart).write_bytes(png)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    regenerate(DOCS, parser.parse_args().check)
