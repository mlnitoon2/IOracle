"""Extract only original runtime data, not the executable or signing metadata."""
import argparse
from pathlib import Path, PurePosixPath
import shutil
import zipfile

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("ipa", type=Path)
    parser.add_argument("--output", type=Path, default=Path("assets"))
    args = parser.parse_args()
    root = args.output.resolve()
    count = 0
    with zipfile.ZipFile(args.ipa) as archive:
        prefix = "Payload/ioracle.app/data/"
        for entry in archive.infolist():
            if entry.is_dir() or not entry.filename.startswith(prefix):
                continue
            relative = PurePosixPath(entry.filename[len(prefix):])
            if not relative.parts or relative.is_absolute() or ".." in relative.parts or any(chr(92) in x or ":" in x for x in relative.parts):
                raise ValueError(f"Unsafe asset path: {entry.filename}")
            destination = (root / "data" / Path(*relative.parts)).resolve()
            if root not in destination.parents:
                raise ValueError(f"Unsafe destination: {destination}")
            destination.parent.mkdir(parents=True, exist_ok=True)
            with archive.open(entry) as source, destination.open("wb") as target:
                shutil.copyfileobj(source, target)
            count += 1
    if not count:
        raise ValueError("No I, Oracle data files found")
    print(f"Imported {count} data files into {root}")

if __name__ == "__main__":
    main()
