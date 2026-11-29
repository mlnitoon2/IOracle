"""Inventory an original I, Oracle IPA and its ARM Mach-O symbol tables."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import plistlib
import struct
import zipfile

def sha(data):
    return hashlib.sha256(data).hexdigest()

def inspect_macho(data):
    magic, count = struct.unpack_from(">II", data)
    if magic != 0xCAFEBABE:
        raise ValueError("Expected a 32-bit universal Mach-O")
    results = []
    for index in range(count):
        cpu, subtype, offset, size, align = struct.unpack_from(">5I", data, 8 + 20 * index)
        if offset + size > len(data):
            raise ValueError("Truncated slice")
        blob = data[offset:offset + size]
        header = struct.unpack_from("<7I", blob)
        if header[0] != 0xFEEDFACE or cpu != 12:
            raise ValueError("Expected little-endian ARM32 Mach-O")
        arch = {6: "armv6", 9: "armv7"}.get(subtype & 0xffffff, str(subtype))
        pos, symtab, cryptid = 28, None, None
        for _ in range(header[4]):
            cmd, length = struct.unpack_from("<II", blob, pos)
            if length < 8 or pos + length > 28 + header[5]:
                raise ValueError("Invalid load command")
            if cmd == 2:
                symtab = struct.unpack_from("<4I", blob, pos + 8)
            elif cmd == 0x21:
                cryptid = struct.unpack_from("<I", blob, pos + 16)[0]
            pos += length
        if symtab is None:
            raise ValueError("Missing symbol table")
        symoff, nsyms, stroff, strsize = symtab
        strings = blob[stroff:stroff + strsize]
        symbols, source_files = [], set()
        for i in range(nsyms):
            name_offset, kind, section, desc, value = struct.unpack_from("<IBBHI", blob, symoff + 12*i)
            if name_offset >= len(strings):
                continue
            end = strings.find(bytes([0]), name_offset)
            if end < 0:
                continue
            name = strings[name_offset:end].decode("utf-8", errors="replace")
            if kind & 0xe0:
                if name.endswith((".cpp", ".mm", ".c", ".h")):
                    source_files.add(name.rsplit("/", 1)[-1])
            elif name:
                symbols.append({"address": f"0x{value:08x}", "type": kind, "section": section, "name": name})
        results.append({"arch": arch, "offset": offset, "size": size, "cryptid": cryptid, "nsyms": nsyms, "symbols": symbols, "source_files": sorted(source_files)})
    return results

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("ipa", type=Path)
    parser.add_argument("--output", type=Path, default=Path("evidence/generated"))
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.ipa) as archive:
        base = "Payload/ioracle.app/"
        info = plistlib.loads(archive.read(base + "Info.plist"))
        executable = archive.read(base + info["CFBundleExecutable"])
        files = []
        for entry in archive.infolist():
            if not entry.is_dir() and entry.filename.startswith(base + "data/"):
                files.append({"path": entry.filename[len(base):], "size": entry.file_size, "sha256": sha(archive.read(entry))})
        summary = {"bundle": info["CFBundleIdentifier"], "version": info["CFBundleVersion"], "ipa_sha256": sha(args.ipa.read_bytes()), "executable_sha256": sha(executable), "data_count": len(files), "extensions": dict(collections.Counter(Path(f["path"]).suffix.lower() for f in files)), "slices": []}
        for result in inspect_macho(executable):
            arch = result["arch"]
            symbols = result.pop("symbols")
            (args.output / f"{arch}_symbols.json").write_text(json.dumps(symbols, indent=2), encoding="utf-8")
            summary["slices"].append(result)
        (args.output / "assets.json").write_text(json.dumps(files, indent=2), encoding="utf-8")
        (args.output / "summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(f"Inventoried {len(files)} assets and {len(summary['slices'])} Mach-O slices")

if __name__ == "__main__":
    main()
