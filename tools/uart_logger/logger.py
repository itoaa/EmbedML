#!/usr/bin/env python3
"""Capture schema v1 JSONL lines from a serial port into data/raw/."""

from __future__ import annotations

import argparse
import json
import sys
from datetime import datetime, timezone
from pathlib import Path

try:
    import serial
except ImportError:
    print("Install pyserial: pip install pyserial", file=sys.stderr)
    raise


def default_out_path(device_id: str, root: Path) -> Path:
    stamp = datetime.now(timezone.utc).strftime("%Y%m%d_%H%M%S")
    folder = root / "data" / "raw" / device_id
    folder.mkdir(parents=True, exist_ok=True)
    return folder / f"{stamp}_schema1.jsonl"


def main() -> int:
    p = argparse.ArgumentParser(description="UART JSONL logger for ESC schema v1")
    p.add_argument("port", help="Serial port, e.g. COM5 or /dev/ttyUSB0")
    p.add_argument("-b", "--baud", type=int, default=115200)
    p.add_argument(
        "-o",
        "--out",
        type=Path,
        default=None,
        help="Output JSONL path (default: data/raw/<device>/timestamp_schema1.jsonl)",
    )
    p.add_argument(
        "--repo-root",
        type=Path,
        default=Path(__file__).resolve().parents[2],
        help="Repo root for default data/ path",
    )
    p.add_argument(
        "--device-id",
        default="unknown",
        help="Used only for default path until first valid sample arrives",
    )
    args = p.parse_args()

    out_path = args.out
    ser = serial.Serial(args.port, args.baud, timeout=1.0)
    print(f"Listening on {args.port} @ {args.baud}", file=sys.stderr)

    f = None
    count = 0
    device_id = args.device_id

    try:
        while True:
            raw = ser.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                print(f"skip non-json: {line[:80]}", file=sys.stderr)
                continue

            if obj.get("schema") != 1 and obj.get("type") != "session":
                print(f"skip unexpected: {obj!r}"[:120], file=sys.stderr)
                continue

            if f is None:
                if "device_id" in obj:
                    device_id = str(obj["device_id"])
                out_path = out_path or default_out_path(device_id, args.repo_root)
                out_path.parent.mkdir(parents=True, exist_ok=True)
                f = out_path.open("a", encoding="utf-8")
                session = {
                    "type": "session",
                    "schema": 1,
                    "started_utc": datetime.now(timezone.utc).isoformat(),
                    "port": args.port,
                    "baud": args.baud,
                    "temp_plan": "C",
                    "temp_map": {
                        "t_mosfet_c": "T1 power-stage",
                        "t_inductor_c": "T2 inductor",
                        "t_ambient_c": "T3 optional until vehicle",
                    },
                }
                f.write(json.dumps(session, ensure_ascii=False) + "\n")
                print(f"Writing {out_path}", file=sys.stderr)

            f.write(json.dumps(obj, ensure_ascii=False) + "\n")
            f.flush()
            count += 1
            if count % 50 == 0:
                print(f"samples: {count}", file=sys.stderr)
    except KeyboardInterrupt:
        print(f"\nStopped. samples={count} file={out_path}", file=sys.stderr)
    finally:
        if f:
            f.close()
        ser.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
