"""Publish the Atlas metadata in a fresh SQLite file and check it before commit."""
import argparse
from contextlib import closing
from hashlib import sha256
from pathlib import Path
import sqlite3
import sys
import tempfile

HERE = Path(__file__).resolve().parent
INDEX = HERE / 'atlas.sqlite'
SCHEMA = (HERE / 'schema.sql').read_text(encoding='utf-8')
PRIVATE = (HERE / 'private.sql').read_text(encoding='utf-8')


def fingerprint():
    docs, tools = HERE.parent/'docs/ct', HERE.parent/'native/ct/tools'
    digest = sha256()
    for f in [docs/'scenes.csv', docs/'fittings.csv', tools.parent/'src/video/interior.h',
              tools/'scene_fittings.py', tools.parent/'tests/atlas_views.json', *sorted((HERE/'chrono').glob('*.json')),
              *sorted((HERE/'chrono').glob('*.py')), HERE/'build.py', HERE/'catalog.py',
              HERE/'discovery.py', HERE/'metrics.py', HERE/'schema.sql', HERE/'private.sql']:
        digest.update(f.read_text(encoding='utf-8').encode())
    return digest.hexdigest()


def tables(db):
    return [name for name, in db.execute(
        "SELECT name FROM sqlite_master WHERE type='table' ORDER BY rowid")]


def attach(db, source):
    db.execute('ATTACH DATABASE ? AS src', (source.resolve().as_uri() + '?mode=ro',))
    db.execute('BEGIN')
    db.execute('PRAGMA defer_foreign_keys=ON')


def copy(db, names):
    # Only use names from our own public schema. Sort by key for stable file contents.
    for name in names:
        keys = sorted((row[5], row[1]) for row in db.execute(f'PRAGMA main.table_info("{name}")') if row[5])
        order = ','.join(f'"{column}"' for _, column in keys)
        db.execute(f'INSERT INTO main."{name}" SELECT * FROM src."{name}" ORDER BY {order}')


def check(path):
    def schema(db):
        return db.execute('SELECT type,name,sql FROM sqlite_master ORDER BY type,name').fetchall()

    with closing(sqlite3.connect(path.resolve().as_uri() + '?mode=ro', uri=True)) as db, \
            closing(sqlite3.connect(':memory:')) as reference:
        reference.executescript(SCHEMA)
        db.execute('PRAGMA trusted_schema=OFF')
        if {'cells', 'ground_types', 'samples', 'artwork'} & set(tables(db)):
            raise ValueError('Private tables in public Atlas schema')
        if (schema(db) != schema(reference) or db.execute('PRAGMA user_version').fetchone()
                != reference.execute('PRAGMA user_version').fetchone()):
            raise ValueError('Only the public Atlas schema can be published')
        if db.execute('PRAGMA integrity_check').fetchall() != [('ok',)] or db.execute(
                'PRAGMA foreign_key_check').fetchone():
            raise ValueError('Invalid Atlas data')
        if db.execute('PRAGMA freelist_count').fetchone()[0]:
            raise ValueError('Unused pages in Atlas. Export to a fresh file.')
        for name in tables(reference):
            columns = list(reference.execute(f'PRAGMA table_info("{name}")'))
            blobs = ' OR '.join(f"typeof({col[1]})='blob'" for col in columns)
            if any(col[2].upper() == 'BLOB' for col in columns) or db.execute(
                    f'SELECT 1 FROM "{name}" WHERE {blobs} LIMIT 1').fetchone():
                raise ValueError(f'Binary data in {name}')
    data = path.read_bytes()
    if any(tag in data for tag in (b'\x89PNG\r\n\x1a\n', b'data:image/', b'CTDATA\0\0', b'WEBPVP8')):
        raise ValueError('Embedded media or game data in Atlas')


def publish(source, target=INDEX):
    # Never copy a private file and drop tables. Deleted pages can retain image data.
    if source.resolve() == target.resolve():
        raise ValueError('Use a separate private database')
    with tempfile.TemporaryDirectory(dir=target.parent) as folder:
        temp = Path(folder) / 'atlas.sqlite'
        with closing(sqlite3.connect(temp, uri=True)) as db:
            db.executescript(SCHEMA)
            attach(db, source)
            copy(db, tables(db))
            db.commit()
        check(temp)
        temp.replace(target)
    print('Published', target)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stdin', action='store_true', help='validate the bytes supplied by the filing hook')
    try:
        if parser.parse_args().stdin:
            with tempfile.TemporaryDirectory() as folder:
                temp = Path(folder) / INDEX.name
                temp.write_bytes(sys.stdin.buffer.read())
                check(temp)
        else:
            check(INDEX)
    except (ValueError, sqlite3.Error) as error:
        parser.exit(1, f'Invalid public Atlas. {error}\n')
    print('Public Atlas schema, integrity and media checks passed')
