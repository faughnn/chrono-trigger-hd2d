#!/usr/bin/env python3
"""Make a phone PDF of the verified gameplay stills for readers without JavaScript."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import subprocess

from reportlab.lib.colors import HexColor
from reportlab.lib.utils import ImageReader
from reportlab.pdfgen.canvas import Canvas


def write(folder, output, pre_gate=False):
    source = folder / 'media'
    frames = json.loads((source / 'phone.json').read_text(encoding='utf-8'))['frames']
    if pre_gate:
        from atlas_media import pre_gate_keys
        keys = pre_gate_keys()
        frames = [f for f in frames if f['key'] in keys]
        if not frames:
            raise ValueError('This atlas has no pre-Gate comparisons')
    frames.sort(key=lambda f: (f['route']=='guardia', f['route']!='opening', f['route'], f['tick']))
    book = Canvas(str(output), pagesize=(400,760), pageCompression=1)
    book.setTitle('Chrono Trigger | Atlas comparisons')
    gold, mint, pale = '#ffcf80', '#87e4c9', '#afc2cf'

    def label(text, y, colour=pale, font='Helvetica', size=12, right=False):
        while book.stringWidth(text,font,size) > 368:
            size -= .5
        book.setFillColor(HexColor(colour))
        book.setFont(font,size)
        if right:
            book.drawRightString(384,y,text)
        else:
            book.drawString(16,y,text)

    for i, f in enumerate(frames, 1):
        panels = [('original', 'Original game')]
        if f.get('mask'):
            if f.get('previous'):
                panels.append(('previous', 'Previous HD-2D'))
            panels.append(('current', 'Updated HD-2D' if f.get('previous') else 'HD-2D'))
        height = 760 + (316 if len(panels) == 3 else 0)
        book.setPageSize((400, height))
        book.setFillColor(HexColor('#0c141c'))
        book.rect(0,0,400,height,stroke=0,fill=1)
        title = f['title']
        book.bookmarkPage(str(i))
        book.addOutlineEntry(title, str(i))
        label('CHRONO TRIGGER   /   '+f['key'],height-25,gold,'Helvetica-Bold',11)
        label(f'{i}   /   {len(frames)}',height-25,right=True)
        label(title,height-58,'#edf4fa','Times-Roman',25)
        if len(panels) == 1:
            label('Original only. The enhanced renderer was inactive.',340)
        for j, (key, name) in enumerate(panels):
            y = height - 368 - 316*j
            label(name,y+284,mint if key=='current' else pale,'Helvetica-Bold',14)
            jpeg = subprocess.check_output(['magick',source/f[key],'-quality','85','jpeg:-'])
            book.drawImage(ImageReader(BytesIO(jpeg)),16,y,width=368,height=276)
        label(f"{f['route']}   /   update {f['tick']:,}   /   field {f['field']}",47,mint,'Courier',12)
        label('Matched English replay  ·  See the interactive atlas for overlays.',24)
        book.showPage()
    book.save()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path, help='atlas_build.py output directory')
    parser.add_argument('pdf', type=Path)
    parser.add_argument('--pre-gate', action='store_true', help='include only the active 1000 AD review')
    args = parser.parse_args()
    write(args.folder, args.pdf, args.pre_gate)
