"""Illustrate the published Atlas locally from one verified cartridge or game.dat."""
import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import shutil
import sqlite3
import struct
import subprocess
import sys
import tempfile
from zipfile import BadZipFile

import numpy as np

import catalog
from chrono.source import Source, TOOLS, catalog as beads, map_digest, media
import export
import shared
from convert import field_moving, field_places, world_map
from convert.cartridge import Cartridge, FILES
from convert.pack import Pack
from mac_cartridges import cartridges

ROOT = shared.HERE.parent


def inputs(path):
    if path:
        yield path
        return
    for existing in (ROOT / 'native/ct/assets/game.dat', ROOT / 'build/linux/game.dat'):
        if existing.is_file():
            yield existing
    for item in sorted((ROOT / 'references').glob('*')):
        if item.is_file() and item.suffix.lower() in ('.sfc', '.smc', '.zip'):
            yield item


def load(path):
    # A Japanese cartridge includes the ending picture missing from the US dump.
    versions = {digest: key for key, (_, digest) in FILES.items()}
    us = None
    for item in inputs(path):
        if item.suffix.lower() == '.dat':
            return 'game.dat', beads.tables(item)
        for data in cartridges(item):
            version = versions.get(hashlib.sha1(data).hexdigest())
            if version == 'jp':
                return version, decode(Cartridge(version, data))
            if version == 'us':
                us = data
    if us is not None:
        return 'us', decode(Cartridge('us', us))
    raise ValueError('Supply an unmodified 4 MiB US or Japanese ROM, a ZIP containing it, or game.dat')


def decode(rom):
    pack = Pack()
    field_places.build(rom, pack)
    field_moving.build(rom, pack)
    world_map.build(rom, pack, wide_clouds=False)
    return {(name, 0): memoryview(data) for name, _, _, data in pack.sections}


def restore(db, version, sections):
    db.executescript(shared.SCHEMA)
    public = shared.tables(db)
    db.executescript(shared.PRIVATE)
    shared.attach(db, shared.INDEX)
    info = dict(db.execute('SELECT * FROM src.metadata'))
    if info.get('catalog') != shared.fingerprint():
        raise ValueError('Atlas and catalogue differ. Use the index from the same checkout.')
    if version != 'us' and info.get('map_source') != map_digest(sections):
        raise ValueError('The map or artwork data does not match this Atlas')

    # Regenerate grids and verify their aggregate signatures against the published index.
    initial = ('eras', 'locations', 'scenes', 'maps', 'categories')
    shared.copy(db, initial)
    source = Source(sections=sections)
    source.fields(db)
    source.worlds(db)
    missing = dict(tilesets="id='F54'", tiles="tileset='F54'", planes="id IN ('L30.1','L30.2')",
                   layers="scene='M088'", tile_usage="scene='M088'")
    for name, ending in missing.items():
        skip = ending if version == 'us' else '0'
        native = f'SELECT * FROM main.{name}'
        expected = f'SELECT * FROM src.{name} WHERE NOT ({skip})'
        if (db.execute(f'{native} EXCEPT {expected} LIMIT 1').fetchone()
                or db.execute(f'{expected} EXCEPT {native} LIMIT 1').fetchone()):
            raise ValueError(f'Cartridge does not match the Atlas in {name}')
        if version == 'us':
            db.execute(f'INSERT INTO main.{name} SELECT * FROM src.{name} WHERE {ending}')
    shared.copy(db, [name for name in public if name not in initial and name not in missing])
    export.store(db, source)
    catalog.validate(db)
    db.commit()
    icons, crops = (db.execute(f'SELECT count(*) FROM {table}').fetchone()[0]
                    for table in ('artwork', 'samples'))
    print(f'{version} · {icons:,} tile images · {crops:,} context images')
    if version == 'us':
        count, = db.execute("SELECT count(*) FROM tile_patterns WHERE scope='All' AND tileset='F54'").fetchone()
        print(f'US version lacks the Japanese ending picture (M088). Its grid and {count} images are unavailable.')


class PortableMedia(media.Media):
    """Use the existing PNG writer if the compact WebP encoder is unavailable."""
    def preview(self, rgb, thumbnail):
        if thumbnail:
            h, w = rgb.shape[:2]
            scale = min(220/w, 180/h, 1)
            xs = np.linspace(0, w - 1, max(1, round(w * scale))).round().astype(int)
            ys = np.linspace(0, h - 1, max(1, round(h * scale))).round().astype(int)
            rgb = rgb[np.ix_(ys, xs)]
        data = export.png(rgb)
        name = hashlib.sha256(data).hexdigest()[:20] + '.png'
        (self.path/name).write_bytes(data)
        return name


def viewer(folder, sections):
    cmd = [sys.executable, TOOLS/'scene_catalog.py', '--check', '--world', folder/'world.sqlite',
           '--html', folder/'atlas.html']
    directory = folder/'media'
    library = media.Media if shutil.which('magick') else PortableMedia
    try:
        content = library(directory).maps_from_sections(sections)
    except subprocess.CalledProcessError:
        print('WebP conversion failed. Using PNG previews instead.')
        content = PortableMedia(directory).maps_from_sections(sections)
    (directory/'index.json').write_text(json.dumps(dict(content, frames=[])), encoding='utf-8')
    cmd.extend(['--media', directory])
    print(len(content['maps']), 'map previews and', len(content['icons']), 'fitting images')
    subprocess.run(cmd, check=True)


def illustrate(path, output):
    targets = ('world.sqlite', 'atlas.html')
    if path and path.resolve() in {(output/name).resolve() for name in targets}:
        raise ValueError('Choose an output directory separate from the input')
    version, sections = load(path)
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        folder = Path(temp)
        with closing(sqlite3.connect(folder/'world.sqlite', uri=True)) as db:
            restore(db, version, sections)
        viewer(folder, sections)
        for name in targets:
            (folder/name).replace(output/name)
            print(output/name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', type=Path, help='ROM, ZIP or game.dat (default: look in standard folders)')
    parser.add_argument('--output', type=Path, default=ROOT/'build/local-atlas')
    args = parser.parse_args()
    try:
        illustrate(args.source, args.output)
    except (OSError, ValueError, sqlite3.Error, BadZipFile, struct.error, KeyError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'Cannot illustrate the Atlas. {error}\n')
