#!/usr/bin/env python3
# Copyright (c) 2026 Diego Asanza
# SPDX-License-Identifier: Apache-2.0
"""Build a pulsegen sequence image and upload it over the serial shell.

Input files are plain text: numbers separated by spaces, commas or line
breaks; '#' starts a comment.

  pulses: pairs of high and low times, in ticks of --tick-ns
  table:  one duty value per sample, 0 .. 2^bits (2^bits = 100 %)

Examples:
  seqtool.py pulses --name burst --tick-ns 10000 burst.txt
  seqtool.py table --name sine --bits 10 --rate 12800 sine.txt
  seqtool.py table ... --out sine.bin     (only write the image)
  seqtool.py info
  seqtool.py erase

The image format is described in src/seq_image.h. Needs pyserial.
"""

import argparse
import base64
import re
import struct
import sys
import time
import zlib

MAGIC = 0x51455350  # "PSEQ"
VERSION = 1
TYPE_PULSES = 1
TYPE_TABLE = 2
NAME_MAX = 12
CHUNK = 256  # bytes per write command, matches the firmware


def read_numbers(path):
    numbers = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0]
            numbers += [int(tok, 0) for tok in re.split(r"[\s,;]+", line) if tok]
    return numbers


def build_image(seq_type, bits, n, param, name, data):
    raw_name = name.encode("ascii")
    if len(raw_name) > NAME_MAX:
        sys.exit(f"name longer than {NAME_MAX} characters")
    head = struct.pack("<IBBBBII12s", MAGIC, VERSION, seq_type, bits, 0, n, param, raw_name)
    crc = zlib.crc32(head + data) & 0xFFFFFFFF
    return head + struct.pack("<I", crc) + data


def pulses_image(args):
    values = read_numbers(args.file)
    if not values or len(values) % 2:
        sys.exit("pulses need pairs of high and low ticks")
    pairs = list(zip(values[0::2], values[1::2]))
    for high, low in pairs:
        if not (0 <= high < 2**32 and 0 <= low < 2**32) or high + low == 0:
            sys.exit(f"bad pulse {high} {low}")
    data = b"".join(struct.pack("<II", h, l) for h, l in pairs)
    return build_image(TYPE_PULSES, 0, len(pairs), args.tick_ns, args.name, data)


def table_image(args):
    samples = read_numbers(args.file)
    top = 1 << args.bits
    if not samples or len(samples) > 65535:
        sys.exit("a table needs 1 to 65535 samples")
    if not 6 <= args.bits <= 16:
        sys.exit("bits must be 6 to 16")
    if any(not 0 <= v <= min(top, 0xFFFF) for v in samples):
        sys.exit(f"samples must be 0 .. {min(top, 0xFFFF)}")
    if args.bits <= 8:
        if any(v > 255 for v in samples):
            sys.exit("8 bit samples must be 0 .. 255")
        data = bytes(samples)
    else:
        data = struct.pack(f"<{len(samples)}H", *samples)
    return build_image(TYPE_TABLE, args.bits, len(samples), args.rate, args.name, data)


class Shell:
    """Line oriented access to the Zephyr shell: each seq command answers
    with a line starting 'ok' or 'error'."""

    ANSI = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")

    def __init__(self, port):
        import serial  # pylint: disable=import-outside-toplevel

        self.ser = serial.Serial(port, 115200, timeout=0.1)
        self.ser.write(b"\r")
        time.sleep(0.2)
        self.ser.reset_input_buffer()

    def run(self, command, timeout=5.0, echo=False):
        self.ser.write(command.encode("ascii") + b"\r")
        buf = b""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            buf += self.ser.read(256)
            while b"\n" in buf:
                raw, buf = buf.split(b"\n", 1)
                line = self.ANSI.sub("", raw.decode("ascii", "replace")).strip("\r ")
                if line.startswith("ok"):
                    return line
                if line.startswith("error"):
                    raise RuntimeError(f"{" ".join(command.split()[:2])}: {line}")
                if echo and line and not line.endswith(command):
                    print(line)
        raise RuntimeError(f"no answer to {command!r}")


def upload(port, image):
    sh = Shell(port)
    sh.run("seq erase")
    for off in range(0, len(image), CHUNK):
        chunk = image[off : off + CHUNK]
        if len(chunk) % 2:
            chunk += b"\xff"  # flash is written in 16 bit units
        sh.run(f"seq write {off} {base64.b64encode(chunk).decode()}")
        print(f"\r{min(off + CHUNK, len(image))}/{len(image)} bytes", end="", flush=True)
    print()
    sh.run("seq commit")
    sh.run("seq info", echo=True)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--port", default="/dev/ttyUSB0")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p = sub.add_parser("pulses", help="upload a pulse list")
    p.add_argument("--tick-ns", type=int, default=10000, help="time base (default 10 us)")

    t = sub.add_parser("table", help="upload a modulation table")
    t.add_argument("--bits", type=int, default=10, help="carrier: 72 MHz / 2^bits")
    t.add_argument("--rate", type=int, required=True, help="sample rate in Hz")

    for s in (p, t):
        s.add_argument("--name", required=True)
        s.add_argument("--out", help="write the image to this file instead")
        s.add_argument("file")

    sub.add_parser("info", help="show the stored sequence")
    sub.add_parser("erase", help="erase the stored sequence")

    args = parser.parse_args()

    try:
        if args.cmd in ("info", "erase"):
            print(Shell(args.port).run(f"seq {args.cmd}", echo=True))
            return

        image = pulses_image(args) if args.cmd == "pulses" else table_image(args)
        if args.out:
            with open(args.out, "wb") as f:
                f.write(image)
            print(f"{len(image)} bytes written to {args.out}")
        else:
            upload(args.port, image)
    except (RuntimeError, OSError) as e:  # serial errors are OSErrors
        sys.exit(str(e))


if __name__ == "__main__":
    main()
