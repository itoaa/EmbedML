#!/usr/bin/env python3
"""Summarize schema v1 JSONL: ranges, reason counts, simple scenario bins."""

from __future__ import annotations

import argparse
import json
import sys
from collections import Counter
from pathlib import Path
from typing import Any


SCENARIOS = {
    "cold_startish": lambda r: (
        r.get("t_mosfet_c") is not None
        and r["t_mosfet_c"] < 15
        and r.get("setpoint", 0) >= 0.8
    ),
    "hot_high_load": lambda r: (
        r.get("t_mosfet_c") is not None
        and r["t_mosfet_c"] >= 70
        and r.get("i_out_a", 0) >= 10
    ),
    "low_vin_load": lambda r: (
        r.get("v_in_v") is not None
        and r["v_in_v"] < 11.0
        and r.get("i_out_a", 0) >= 5
    ),
    "high_rpm_low_i": lambda r: (
        r.get("rpm", 0) >= 2000 and abs(r.get("i_out_a", 0)) < 3
    ),
    "low_rpm_high_i": lambda r: (
        r.get("rpm", 0) < 500 and abs(r.get("i_out_a", 0)) >= 15
    ),
    "near_max_setpoint": lambda r: r.get("setpoint", 0) >= 0.95,
}


def load_samples(path: Path) -> list[dict[str, Any]]:
    rows: list[dict[str, Any]] = []
    with path.open(encoding="utf-8-sig") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            obj = json.loads(line)
            if obj.get("type") == "session":
                continue
            if obj.get("schema") != 1:
                continue
            rows.append(obj)
    return rows


def min_max(rows: list[dict[str, Any]], key: str) -> tuple[Any, Any, int]:
    vals = [r[key] for r in rows if r.get(key) is not None]
    if not vals:
        return None, None, 0
    return min(vals), max(vals), len(vals)


def main() -> int:
    p = argparse.ArgumentParser(description="Coverage summary for ESC JSONL logs")
    p.add_argument("jsonl", type=Path, help="Path to schema1 JSONL file")
    args = p.parse_args()

    rows = load_samples(args.jsonl)
    if not rows:
        print("No schema=1 samples found", file=sys.stderr)
        return 1

    print(f"file: {args.jsonl}")
    print(f"samples: {len(rows)}")
    devices = Counter(r.get("device_id", "?") for r in rows)
    print(f"devices: {dict(devices)}")
    print(f"log_reason: {dict(Counter(r.get('log_reason') for r in rows))}")
    print(f"i_out_sensor: {dict(Counter(r.get('i_out_sensor') for r in rows))}")

    print("\nranges (min .. max, n):")
    for key in (
        "v_in_v",
        "i_in_a",
        "v_out_v",
        "i_out_a",
        "duty",
        "rpm",
        "setpoint",
        "t_mosfet_c",
        "t_inductor_c",
        "t_ambient_c",
    ):
        lo, hi, n = min_max(rows, key)
        print(f"  {key:14} {lo} .. {hi}  (n={n})")

    print("\nscenario counts (heuristic bins):")
    for name, fn in SCENARIOS.items():
        c = sum(1 for r in rows if fn(r))
        print(f"  {name:18} {c}")

    ambient_n = sum(1 for r in rows if r.get("t_ambient_c") is not None)
    print(f"\nambient present: {ambient_n}/{len(rows)} "
          f"(plan C: add T3 before vehicle)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
