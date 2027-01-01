"""Find the player's two original dumps without relying on the filenames."""
import hashlib
from pathlib import Path
import subprocess
from zipfile import ZipFile, is_zipfile
from convert.cartridge import FILES, ROOT

SIZE = 4 * 1024 * 1024


def cartridges(path):
    if is_zipfile(path):
        with ZipFile(path) as archive:
            for entry in archive.infolist():
                if entry.file_size == SIZE and not entry.is_dir():
                    yield archive.read(entry)
    elif path.stat().st_size == SIZE:
        yield path.read_bytes()


def prepare(folder, pick):
    folder.mkdir(exist_ok=True, parents=True)
    needed = {digest: folder / name for name, digest in FILES.values()}
    for path in folder.iterdir():
        if not path.is_file() or path.suffix.lower() not in ('.sfc', '.smc', '.zip'):
            continue
        for data in cartridges(path):
            target = needed.pop(hashlib.sha1(data).hexdigest(), None)
            if target and target != path:
                with target.open('xb') as out:
                    out.write(data)
    for digest, target in needed.items():
        path = pick(target.name)
        for data in cartridges(path):
            if hashlib.sha1(data).hexdigest() == digest:
                with target.open('xb') as out:
                    out.write(data)
                break
        else:
            raise SystemExit(f'Expected an unmodified 4 MiB dump of {target.name} or a ZIP containing it.')


def choose(name):
    script = f'POSIX path of (choose file with prompt "Select {name} or its ZIP")'
    return Path(subprocess.check_output(['osascript', '-e', script], text=True).rstrip('\n'))


if __name__ == '__main__':
    prepare(Path(ROOT) / 'references', choose)
