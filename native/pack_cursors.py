"""Lossless, deterministic cursor pack for the EXE-only update path."""
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parent
SLOTS = ('static ibeam hand help no cross sizewe sizens sizenwse sizenesw '
         'sizeall up pin person wait app').split()


def build(path):
    with zipfile.ZipFile(path, 'w') as archive:
        for skin in range(2, 9):
            for slot in SLOTS:
                ext = 'ani' if skin >= 7 or slot in ('wait', 'app') else 'cur'
                name = f'k{skin}_{slot}.{ext}'
                data = (ROOT / 'cursors' / name).read_bytes()
                archive.writestr(zipfile.ZipInfo(name), data, zipfile.ZIP_DEFLATED, 9)


if __name__ == '__main__':
    build(ROOT / 'cursors.bundle')
