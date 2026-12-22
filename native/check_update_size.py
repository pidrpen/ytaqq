"""Old clients limit both direct downloads and GitHub blob JSON to 16 MiB."""
from pathlib import Path
import sys

LIMIT = 16 * 1024 * 1024


def check_exe(path):
    size = path.stat().st_size
    # GitHub's JSON blob wraps base64 at 60 columns with escaped newlines.
    # Reserve 16 KiB for metadata, in addition to the wrapping overhead.
    encoded = 4 * ((size + 2) // 3)
    response = encoded + 2 * ((encoded + 59) // 60) + 16384
    if response > LIMIT:
        raise SystemExit(f'Legacy updater limit exceeded: EXE {size}, GitHub JSON budget {response} > {LIMIT}')
    print(f'Update size OK: EXE {size}, GitHub JSON budget {response} <= {LIMIT}')


if __name__ == '__main__':
    check_exe(Path(sys.argv[1]))
