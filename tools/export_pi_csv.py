#!/usr/bin/env python3
"""Read-only PC Stats Display Pi preview 4 recorder export. No dependencies."""
import argparse
import csv
import datetime as dt
from pathlib import Path
import re
import struct
import sys
import zlib

SIZE = 100
MIN_EPOCH = 1577836800000
MAX_EPOCH = 4102444799999
DAY_MS = 86400000
ID = re.compile(r"[0-9a-f]{32}")
DATED = re.compile(r"D([0-9]{7})\.psr", re.I)
KINDS = ("sample", "telemetry_lost", "telemetry_resumed", "cable_fault_changed")
CLOCKS = ("unknown", "sender", "ntp")
HEADER = ["machine_id", "computer_name", "utc_iso", "utc_epoch_ms", "clock_source",
          "receiver_uptime_ms", "sender_session", "sender_sequence", "event",
          "cpu_temp_c", "cpu_load_pct", "gpu_temp_c", "gpu_load_pct", "ram_pct",
          "vram_pct", "cable1_temp_c", "cable2_temp_c", "cable1_fault", "cable2_fault",
          "down_kib_s", "up_kib_s"]


def decode(row, machine, day):
    if len(row) != SIZE or row[:4] != b"PSR4":
        raise ValueError("invalid row size or magic")
    if (zlib.crc32(row[:96]) & 0xffffffff) != struct.unpack_from("<I", row, 96)[0]:
        raise ValueError("CRC mismatch")
    utc, uptime, seq = struct.unpack_from("<QII", row, 4)
    values = struct.unpack_from("<8H", row, 20)
    valid, faults, kind, clock = row[36:40]
    flags = row[56]
    if faults > 3 or kind >= len(KINDS) or clock >= len(CLOCKS) or flags > 3:
        raise ValueError("invalid row flags")
    if utc:
        if not MIN_EPOCH <= utc <= MAX_EPOCH or clock == 0 or utc // DAY_MS != day:
            raise ValueError("invalid datetime/day")
        timestamp = dt.datetime.fromtimestamp(utc / 1000, dt.timezone.utc).isoformat(timespec="milliseconds").replace("+00:00", "Z")
    else:
        if day or clock:
            raise ValueError("unexpected missing timestamp")
        timestamp = ""
    if valid & (faults << 6):
        raise ValueError("faulted reading marked valid")
    name = row[60:96].rstrip(b"\x00").decode("ascii")
    if not re.fullmatch(r"[A-Za-z0-9_-]{1,36}", name):
        raise ValueError("invalid name")
    session = row[40:48].hex()
    if session == "0" * 16:
        raise ValueError("invalid session")
    down, up = struct.unpack_from("<II", row, 48)
    # Missing measurements and network rates remain empty, not zero.
    metrics = [f"{v // 10}.{v % 10}" if valid & (1 << i) else "" for i, v in enumerate(values)]
    return [machine, name, timestamp, utc or "", CLOCKS[clock], uptime, session,
            seq, KINDS[kind], *metrics, (faults & 1) if kind != 1 else "",
            ((faults >> 1) & 1) if kind != 1 else "", down if flags & 1 else "",
            up if flags & 2 else ""]


def export(sd, out, selected=None):
    root = sd / "pcstats-log"
    if not root.is_dir():
        raise ValueError(f"No Pi recorder directory: {root}")
    # Never write into the device's recording tree or overwrite an existing export.
    if out.resolve().is_relative_to(root.resolve()):
        raise ValueError("Choose an output folder outside the SD recording directory")
    hosts = [p for p in sorted(root.iterdir()) if p.is_dir() and not p.is_symlink()
             and ID.fullmatch(p.name) and int(p.name, 16) and (not selected or p.name == selected)]
    if not hosts:
        raise ValueError("No matching recorded machine IDs")
    out.mkdir(parents=True, exist_ok=True)
    bad = total = 0
    for host in hosts:
        files = []
        for file in host.iterdir():
            if not file.is_file() or file.is_symlink():
                continue
            match = DATED.fullmatch(file.name)
            if match:
                day = int(match.group(1))
                if MIN_EPOCH // DAY_MS <= day <= MAX_EPOCH // DAY_MS:
                    files.append((day, file))
            elif file.name.lower() == "undated.psr":
                files.append((0, file))
        if not files:
            continue
        count = skipped = 0
        target = out / f"PCStats_{host.name}.csv"
        with target.open("x", newline="", encoding="utf-8") as stream:
            writer = csv.writer(stream)
            writer.writerow(HEADER)
            # Dated files in chronological order; undated records last.
            for day, file in sorted(files, key=lambda pair: pair[0] or 99999999):
                with file.open("rb") as source:
                    offset = 0
                    while row := source.read(SIZE):
                        try:
                            writer.writerow(decode(row, host.name, day))
                            count += 1
                        except (ValueError, UnicodeError) as error:
                            skipped += 1
                            if skipped <= 10:
                                print(f"WARNING: {file.name} offset {offset}: {error}", file=sys.stderr)
                        offset += SIZE
            stream.flush()
        total += count
        bad += skipped
        print(f"{target}: {count:,} valid rows, {skipped:,} invalid/incomplete skipped")
    if not total:
        print("No valid recording rows exported.", file=sys.stderr)
        return 2
    print(f"Total {total:,} valid rows. Source recordings unchanged.")
    return 2 if bad else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sd-root", type=Path, required=True, help="SD card root, e.g. E:\\")
    parser.add_argument("--out-dir", type=Path, default=Path("PCStats-Pi-CSV-" + dt.datetime.now().strftime("%Y%m%d-%H%M%S")))
    parser.add_argument("--machine", choices=None, help="Optional exact 32-character machine ID")
    args = parser.parse_args()
    if args.machine and not ID.fullmatch(args.machine):
        parser.error("machine must be a 32-character lowercase hexadecimal ID")
    try:
        return export(args.sd_root, args.out_dir, args.machine)
    except (OSError, ValueError) as error:
        print(f"EXPORT STOPPED: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
