#!/usr/bin/env python3
"""Publish matched wall_72.py frames as an offline flipbook and phone PDF."""
import argparse
from base64 import b64encode
from io import BytesIO
import json
from pathlib import Path
import subprocess

from reportlab.lib.colors import HexColor
from reportlab.lib.utils import ImageReader
from reportlab.pdfgen.canvas import Canvas

MODES = ('original', 'current', 'fixed72')
# Lead with a full back wall, a window, a raised landing and an unchanged room.
FIRST = ('M017', 'M055', 'V012.2', 'M001')
GUIDES = {
    'M017': 'Compare the shelves, the wall lamp and the top of the door.',
    'M055': 'Look above the left bed for a strip of window above the frame.',
    'V012.2': 'Follow the banister from the stair foot to the upper landing.',
    'V002.1': 'Both 3D views draw Crono above the blanket during sleep.',
    'V002.2': 'Check the wood above the window as the curtains open.',
    'M004': 'Compare the shelf height and the wall behind the white curtain.',
    'M053': 'Use the lamps and the shelf behind the counter as landmarks.',
}


def describe(row):
    deck = row['deck']
    height = row['current'] - deck
    trial = row['fixed'] - deck
    title = row['title']
    if row['field'] == 2:
        title = 'Crono’s bedroom · ' + title.lower()
    if not row['changed']:
        note = 'Both HD-2D frames are pixel-identical before compression.'
    elif deck:
        note = f"The {deck} px landing raises the wall top from {row['current']} to {row['fixed']} px overall."
    elif height > row['span']:
        note = f"Window clearance raises the measured {row['span']} px to {height} px."
    else:
        note = f'The trial adds {trial-height} px above the same supporting floor.'
    return dict(title=title, scene=row['scene'], tick=row['tick'], height=height, trial=trial,
                guide=GUIDES.get(row['scene'], 'Wall heights use map pixels before camera projection.'), note=note)


def image(path, *options):
    return subprocess.check_output(['magick', path, '-strip', *options])


def write(folder, output):
    rows = json.loads((folder/'walls.json').read_text(encoding='utf-8'))
    rows.sort(key=lambda r: (FIRST.index(r['scene']) if r['scene'] in FIRST else len(FIRST),
                             r['scene'] == 'M001' and r['title'] != 'Crono’s kitchen'))
    book = Canvas(str(output.with_suffix('.pdf')), pagesize=(384, 1008), pageCompression=1)
    book.setTitle('Chrono Trigger HD-2D | The 72 px wall test')
    gold, mint, pale = '#ffcb81', '#88e7cd', '#bed2df'

    def label(text, y, colour=pale, font='Helvetica', size=12, right=False):
        while book.stringWidth(text, font, size) > 352:
            size -= .5
        book.setFont(font, size)
        book.setFillColor(HexColor(colour))
        if right:
            book.drawRightString(368, 1008-y, text)
        else:
            book.drawString(16, 1008-y, text)

    data = []
    for i, r in enumerate(rows):
        page = describe(r)
        book.bookmarkPage(str(i))
        book.addOutlineEntry(page['title'], str(i))
        book.setFillColor(HexColor('#0d151e'))
        book.rect(0, 0, 384, 1008, fill=1, stroke=0)
        label(f"1000 AD    /    WALL HEIGHT    /    {r['scene']}", 23, gold, 'Helvetica-Bold', 11)
        label(f'{i+1:02}   /   {len(rows):02}', 23, right=True)
        label(page['title'], 53, '#fffaf1', 'Times-Roman', 25)
        label(page['guide'], 73)
        frames = []
        for k, mode in enumerate(MODES):
            y = 101 + k*294
            caption = ('Original game', 'Current HD-2D', 'Fixed height')[k]
            detail = (f"Update {r['tick']:,}", f"{page['height']} px", f"{page['trial']} px")[k]
            colour = (pale, mint, gold)[k]
            label(caption, y, colour, 'Helvetica-Bold', 15)
            label(detail, y, colour, 'Helvetica-Bold', 13, right=True)
            if k != 2 or r['changed']:
                path = folder/r['route']/mode/f"{r['index']:06}.ppm"
                full = image(path, '-quality', '86', 'webp:-')
                frames.append(b64encode(full).decode('ascii'))
                small = image(path, '-resize', '640x480', '-sampling-factor', '4:4:4',
                              '-quality', '80', 'jpeg:-')
                photo = ImageReader(BytesIO(small))
            book.drawImage(photo, 16, 1008-y-272, 352, 264)
        label(page['note'], 987, '#e1ecf5', size=13)
        book.showPage()
        data.append(dict(page, frames=frames))
    book.save()
    template = Path(__file__).with_suffix('.html').read_text(encoding='utf-8')
    payload = json.dumps(data, ensure_ascii=False).replace('<', r'\u003c')
    output.with_suffix('.html').write_text(template.replace('/*FRAMES*/', payload), encoding='utf-8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('output', type=Path, help='Output path without the .html or .pdf extension')
    args = parser.parse_args()
    write(args.folder, args.output)
