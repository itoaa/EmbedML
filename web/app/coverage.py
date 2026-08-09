from __future__ import annotations

from collections import Counter
from pathlib import Path
from typing import Any

from .storage import iter_samples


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


def _min_max(rows: list[dict[str, Any]], key: str) -> dict[str, Any]:
    vals = [r[key] for r in rows if r.get(key) is not None]
    if not vals:
        return {"min": None, "max": None, "n": 0}
    return {"min": min(vals), "max": max(vals), "n": len(vals)}


def summarize_file(path: Path, sample_limit: int = 50000) -> dict[str, Any]:
    rows: list[dict[str, Any]] = []
    for i, row in enumerate(iter_samples(path)):
        rows.append(row)
        if i + 1 >= sample_limit:
            break

    if not rows:
        return {"samples": 0, "path": str(path)}

    ranges = {
        k: _min_max(rows, k)
        for k in (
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
        )
    }
    scenarios = {name: sum(1 for r in rows if fn(r)) for name, fn in SCENARIOS.items()}
    ambient_n = sum(1 for r in rows if r.get("t_ambient_c") is not None)

    # lightweight series for charts (downsample)
    step = max(1, len(rows) // 400)
    series = [
        {
            "ts_ms": r.get("ts_ms"),
            "i_out_a": r.get("i_out_a"),
            "duty": r.get("duty"),
            "rpm": r.get("rpm"),
            "t_mosfet_c": r.get("t_mosfet_c"),
            "setpoint": r.get("setpoint"),
        }
        for i, r in enumerate(rows)
        if i % step == 0
    ]

    return {
        "path": str(path),
        "samples": len(rows),
        "truncated": len(rows) >= sample_limit,
        "devices": dict(Counter(r.get("device_id", "?") for r in rows)),
        "log_reason": dict(Counter(r.get("log_reason") for r in rows)),
        "i_out_sensor": dict(Counter(r.get("i_out_sensor") for r in rows)),
        "ranges": ranges,
        "scenarios": scenarios,
        "ambient_present": ambient_n,
        "temp_plan": "C",
        "series": series,
    }
