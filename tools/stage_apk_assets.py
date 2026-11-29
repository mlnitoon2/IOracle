"""Normalize original game data from assets.zip into Android's assets/data."""
import argparse
import hashlib
from pathlib import Path, PurePosixPath
import shutil
import stat
import zipfile

ANCHOR = "gfx/loading/iOracle_splash_01.png"

def stage(archive, output):
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(archive) as source:
        entries = [e for e in source.infolist() if not e.is_dir()]
        roots = [e.filename[:-len(ANCHOR)] for e in entries
                 if e.filename.endswith(ANCHOR) and
                 (e.filename == ANCHOR or e.filename[:-len(ANCHOR)].endswith("/"))]
        if len(roots) != 1:
            raise ValueError("Expected exactly one game data root containing " + ANCHOR)
        prefix = roots[0]
        names = {}
        for e in entries:
            if not e.filename.startswith(prefix):
                continue
            name = e.filename[len(prefix):]
            if name.startswith("__MACOSX/") or name.endswith("/.DS_Store") or name == ".DS_Store":
                continue
            parts = name.split("/")
            if (not name or PurePosixPath(name).is_absolute() or "\\" in name
                    or ":" in name or any(x in ("", ".", "..") for x in parts)
                    or any(ord(c) < 32 for c in name) or stat.S_ISLNK(e.external_attr >> 16)):
                raise ValueError("Unsafe asset path: " + name)
            if name.casefold() in names:
                raise ValueError("Duplicate asset: " + name)
            names[name.casefold()] = (name, e)
        for required in (ANCHOR, "xml_bin/loading_animation.bin", "xml_bin/bbb_splash.bin",
                         "menus/mainmenu.xml"):
            if required.casefold() not in names or names[required.casefold()][0] != required:
                raise ValueError("Missing case-sensitive required asset: " + required)
        data = output / "data"
        if data.exists():
            shutil.rmtree(data)
        data.mkdir()
        digest = hashlib.sha256()
        manifest = []
        for name, e in sorted(names.values(), key=lambda item: item[0]):
            path = data / Path(*PurePosixPath(name).parts)
            path.parent.mkdir(parents=True, exist_ok=True)
            with source.open(e) as inp, path.open("wb") as out:
                shutil.copyfileobj(inp, out)
            digest.update(name.encode("utf-8") + b"\0" + hashlib.sha256(path.read_bytes()).digest())
            manifest.append(name)
        (output / "ioracle-assets.txt").write_text(digest.hexdigest()+"\n"+
             "\n".join(manifest)+"\n", encoding="utf-8")
        return len(manifest)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    print(f"Staged {stage(a.archive, a.output)} original assets")
