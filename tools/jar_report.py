#!/usr/bin/env python3
"""Read-only inventory of local Java ME archives. Prints JSON to stdout."""

import argparse
from collections import Counter
import io
import json
from pathlib import Path
import re
import struct
import zipfile


MAX_ENTRY = 8 * 1024 * 1024
EXTERNAL = re.compile(
    r"(?:java/|javax/|com/nokia/|com/siemens/|com/sonyericsson/|"
    r"com/motorola/|com/samsung/)[\w/$]+", re.ASCII
)


def manifest_fields(data):
    fields = {}
    unfolded = re.sub(rb"\r?\n ", b"", data)
    for line in unfolded.splitlines():
        if not line:
            break
        key, separator, value = line.partition(b": ")
        if separator:
            fields[key.decode("ascii").lower()] = value.decode("utf-8", "replace")
    return fields


def class_references(data):
    if data[:4] != b"\xca\xfe\xba\xbe":
        raise ValueError("invalid class magic")
    stream = io.BytesIO(data)
    stream.seek(6)
    major, count = struct.unpack(">HH", stream.read(4))
    sizes = {
        3: 4, 4: 4, 5: 8, 6: 8, 7: 2, 8: 2, 9: 4, 10: 4, 11: 4,
        12: 4, 15: 3, 16: 2, 17: 4, 18: 4, 19: 2, 20: 2,
    }
    references = set()
    index = 1
    while index < count:
        tag = stream.read(1)
        if not tag:
            raise ValueError("truncated constant pool")
        kind = tag[0]
        if kind == 1:
            length, = struct.unpack(">H", stream.read(2))
            value = stream.read(length)
            if len(value) != length:
                raise ValueError("truncated UTF-8 constant")
            references.update(EXTERNAL.findall(value.decode("ascii", "replace")))
        else:
            if kind not in sizes:
                raise ValueError(f"unknown constant pool tag {kind}")
            if len(stream.read(sizes[kind])) != sizes[kind]:
                raise ValueError("truncated constant pool entry")
        index += 2 if kind in (5, 6) else 1
    return major, references


def asset_type(header, suffix):
    if len(header) >= 24 and header.startswith(b"\x89PNG\r\n\x1a\n"):
        if header[8:16] == b"\x00\x00\x00\rIHDR":
            return "png", struct.unpack_from(">II", header, 16)
    if len(header) >= 10 and header[:6] in (b"GIF87a", b"GIF89a"):
        return "gif", struct.unpack_from("<HH", header, 6)
    if header.startswith(b"MThd"):
        return "midi", None
    if header.startswith(b"\xff\xd8\xff"):
        return "jpeg", None
    return suffix, None


def inventory(path):
    with zipfile.ZipFile(path) as jar:
        entries = [entry for entry in jar.infolist() if not entry.is_dir()]
        if len({entry.filename for entry in entries}) != len(entries):
            raise ValueError("duplicate ZIP entries")
        manifest = jar.getinfo("META-INF/MANIFEST.MF")
        if manifest.file_size > MAX_ENTRY:
            raise ValueError("manifest exceeds inspection limit")
        fields = manifest_fields(jar.read(manifest))
        classes = Counter()
        references = set()
        formats = {}
        paths_by_format = {}
        images = Counter()
        error_entries = []
        for entry in entries:
            suffix = Path(entry.filename).suffix.lower().lstrip(".") or "(no suffix)"
            try:
                with jar.open(entry) as content:
                    if suffix == "class":
                        if entry.file_size > MAX_ENTRY:
                            raise ValueError("class exceeds inspection limit")
                        major, names = class_references(content.read(MAX_ENTRY + 1))
                        classes[major] += 1
                        references.update(names)
                        detected, dimensions = "class", None
                    else:
                        detected, dimensions = asset_type(content.read(24), suffix)
            except (EOFError, ValueError, RuntimeError, NotImplementedError, struct.error,
                    zipfile.BadZipFile) as error:
                error_entries.append({"entry": entry.filename, "error": str(error)})
                detected, dimensions = suffix, None
            counters = formats.setdefault(detected, Counter())
            counters.update(files=1, raw_bytes=entry.file_size,
                            compressed_bytes=entry.compress_size)
            paths_by_format.setdefault(detected, []).append(entry.filename)
            if dimensions:
                images[dimensions] += 1

        return {
            "archive": str(path),
            "manifest": fields,
            "entries": len(entries),
            "class_files": formats.get("class", {}).get("files", 0),
            "parsed_classes_by_major": dict(classes),
            "external_class_candidates": sorted(references),
            "formats": formats,
            "paths_by_format": paths_by_format,
            "dimensions_png_gif": {f"{w}x{h}": n for (w, h), n in sorted(images.items())},
            "raw_bytes": sum(entry.file_size for entry in entries),
            "compressed_payload_bytes": sum(entry.compress_size for entry in entries),
            "known_images_rgba8_resident_bytes": sum(4 * w * h * n
                                                     for (w, h), n in images.items()),
            "largest_raw_entry_bytes": max((entry.file_size for entry in entries), default=0),
            "errors": error_entries,
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("jar", nargs="+", type=Path)
    args = parser.parse_args()
    reports = []
    failed = False
    for path in args.jar:
        try:
            report = inventory(path)
            failed |= bool(report["errors"])
        except (OSError, ValueError, KeyError, zipfile.BadZipFile) as error:
            report = {"archive": str(path), "error": str(error)}
            failed = True
        reports.append(report)
    print(json.dumps(reports, ensure_ascii=False, indent=2, sort_keys=True))
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
