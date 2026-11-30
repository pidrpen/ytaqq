"""Prepare the pinned, official Microsoft WebView2 SDK for the x64 native build."""
import hashlib
from pathlib import Path
import shutil
import tempfile
import urllib.request
import zipfile

VERSION = "1.0.3650.58"
SHA256 = "911a472128c82ac8baa0c486c23342cc9dd6e7dc50d754e676726642ca065c60"
URL = (
    "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/"
    f"{VERSION}/microsoft.web.webview2.{VERSION}.nupkg"
)
HEADER_SHA256 = "c8194b5f26b39f203e148f923c2274d45f3dc10ecd02fef5485cf51191859ece"
FILES = {
    "build/native/include/WebView2.h": (
        "WebView2.h", "87af22891022df025761b3b9d056c96770ef125854c90e748e2864b0196e4d1f"
    ),
    "build/native/x64/WebView2Loader.dll": (
        "WebView2Loader.dll", "8427b1fc58ec707813e5c0a51eb5d69397bb333250a7b891be4d3b123f1e0f1c"
    ),
}


def valid(path, expected):
    return path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest() == expected


def main():
    out = Path(__file__).resolve().parent.parent / "build" / "webview2"
    out.mkdir(parents=True, exist_ok=True)
    if all(valid(out / name, HEADER_SHA256 if name == "WebView2.h" else digest)
           for name, digest in FILES.values()):
        return
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        tmp = Path(tmp)
        package = tmp / "sdk.nupkg"
        print(f"Preparing Microsoft WebView2 SDK {VERSION}")
        with urllib.request.urlopen(URL, timeout=90) as response, package.open("wb") as dest:
            shutil.copyfileobj(response, dest)
        if not valid(package, SHA256):
            raise SystemExit("WebView2 SDK SHA-256 mismatch")
        with zipfile.ZipFile(package) as archive:
            for member, (name, digest) in FILES.items():
                candidate = tmp / name
                candidate.write_bytes(archive.read(member))
                if not valid(candidate, digest):
                    raise SystemExit(f"WebView2 SDK member SHA-256 mismatch: {name}")
                if name == "WebView2.h":
                    # Debian MinGW spells this system header eventtoken.h; Windows
                    # is case-insensitive. Only normalize the include after verification.
                    raw = candidate.read_bytes()
                    candidate.write_bytes(raw.replace(b'#include "EventToken.h"', b'#include "eventtoken.h"'))
                    if not valid(candidate, HEADER_SHA256):
                        raise SystemExit("Normalized WebView2 header SHA-256 mismatch")
                candidate.replace(out / name)


if __name__ == "__main__":
    main()
