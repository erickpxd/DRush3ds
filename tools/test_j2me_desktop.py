#!/usr/bin/env python3
"""Capture private test frames from the FreeJ2ME-Plus 1.52 Libretro Java frontend."""

import argparse
import hashlib
import os
from pathlib import Path
import select
import shutil
import struct
import subprocess
import tempfile
import time
import urllib.parse
import zlib


def read_exact(pipe, size, deadline):
    data = bytearray()
    while len(data) < size:
        if not select.select([pipe], [], [], max(0, deadline - time.monotonic()))[0]:
            raise TimeoutError("FreeJ2ME-Plus did not return data")
        chunk = os.read(pipe.fileno(), size - len(data))
        if not chunk:
            raise EOFError("FreeJ2ME-Plus closed its output pipe")
        data.extend(chunk)
    return bytes(data)


def capture(pipe):
    deadline = time.monotonic() + 5
    while read_exact(pipe, 1, deadline) != b"\xfe":
        if time.monotonic() >= deadline:
            raise TimeoutError("no framebuffer marker")
    header = b"\xfe" + read_exact(pipe, 15, deadline)
    width, height = struct.unpack_from(">HH", header, 1)
    if not (1 <= width <= 800 and 1 <= height <= 800):
        raise ValueError(f"invalid framebuffer size {width}x{height}")
    if header[14]:
        raise RuntimeError("the frontend requested a restart")
    return width, height, read_exact(pipe, width * height * 3, deadline)


def write_png(path, width, height, pixels):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    stride = width * 3
    rows = b"".join(b"\0" + pixels[i:i + stride] for i in range(0, len(pixels), stride))
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows))
        + chunk(b"IEND", b"")
    )


def send(proc, kind, value=0, payload=b""):
    proc.stdin.write(struct.pack(">BI", kind, value) + payload)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frontend", type=Path, help="freej2me-lr.jar from version 1.52")
    parser.add_argument("midlet", type=Path)
    parser.add_argument("--width", type=int, default=320)
    parser.add_argument("--height", type=int, default=240)
    parser.add_argument("--keys", nargs="*", type=int, default=[],
                        help="Libretro key indexes: 0–3 directions, 7 action, 8/9 soft keys")
    parser.add_argument("--save-from", type=Path, help="copy RMS data from a previous test")
    args = parser.parse_args()
    frontend = args.frontend.resolve(strict=True)
    midlet = args.midlet.resolve(strict=True)
    if not (1 <= args.width <= 800 and 1 <= args.height <= 800):
        parser.error("width and height must be in 1–800")
    if any(not 0 <= key <= 19 for key in args.keys):
        parser.error("key indexes must be in 0–19")
    if args.save_from is not None and not (args.save_from / "rms").is_dir():
        parser.error("--save-from must point to a previous test with an rms directory")

    private = Path(__file__).resolve().parents[1] / "private"
    private.mkdir(exist_ok=True)
    run_dir = Path(tempfile.mkdtemp(prefix="j2me-test.", dir=private))
    if args.save_from is not None:
        shutil.copytree(args.save_from / "rms", run_dir / "rms")
    print(f"Private test output: {run_dir}", flush=True)
    settings = [args.width, args.height, 0, 0, 30, 0] + [0] * 20
    with (run_dir / "stderr.log").open("wb") as errors, subprocess.Popen(
        ["java", "-Djava.awt.headless=true", "-Dfile.encoding=ISO_8859_1",
         "-Djava.util.prefs.userRoot=" + str(run_dir),
         "-jar", str(frontend), *map(str, settings)],
        cwd=run_dir, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=errors, bufsize=0,
    ) as proc:
        try:
            ready = b"+READY\n"
            deadline = time.monotonic() + 5
            prefix = bytearray()
            while not prefix.endswith(ready):
                prefix.extend(read_exact(proc.stdout, 1, deadline))
                if len(prefix) > 8192 or time.monotonic() >= deadline:
                    raise TimeoutError("no readiness signal")
            path = urllib.parse.quote(str(midlet)).encode("ascii")
            send(proc, 10, len(path), path)
            for number, key in enumerate([None, *args.keys]):
                if key is not None:
                    send(proc, 3, key)
                    time.sleep(0.15)
                    send(proc, 2, key)
                time.sleep(2.5 if number == 0 else 0.8)
                send(proc, 15)
                width, height, pixels = capture(proc.stdout)
                frame = run_dir / f"frame-{number:02d}.png"
                write_png(frame, width, height, pixels)
                print(f"{frame.name} {width}x{height} {hashlib.sha256(pixels).hexdigest()}",
                      flush=True)
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == "__main__":
    main()
