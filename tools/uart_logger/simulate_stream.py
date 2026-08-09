#!/usr/bin/env python3
"""Emit synthetic schema v1 JSONL to stdout (test host tools without MCU)."""

from __future__ import annotations

import json
import math
import time


def main() -> None:
    t0 = time.time()
    i = 0
    while True:
        t_ms = int((time.time() - t0) * 1000)
        phase = i / 50.0
        # idle most of the time, then a setpoint step
        if (i % 200) < 20:
            setpoint = 0.95
            duty = 0.7 + 0.1 * math.sin(phase)
            i_out = 18.0 + 4.0 * math.sin(phase * 3)
            rpm = 1500 + 200 * math.sin(phase)
            reason = "burst" if (i % 200) < 5 else "delta"
        else:
            setpoint = 0.0
            duty = 0.0
            i_out = 0.05
            rpm = 0.0
            reason = "heartbeat"

        sample = {
            "schema": 1,
            "ts_ms": t_ms,
            "device_id": "esc-sim-01",
            "hw_rev": "a0",
            "fw_rev": "0.1.0-sim",
            "v_in_v": 12.6 - 0.1 * (i_out / 20.0),
            "i_in_a": None,
            "v_out_v": round(12.6 * duty, 3),
            "i_out_a": round(i_out, 3),
            "i_out_sensor": "shunt",
            "duty": round(duty, 4),
            "rpm": round(rpm, 1),
            "setpoint": setpoint,
            "enable": True,
            "dir": 1,
            "t_mosfet_c": round(25.0 + i_out * 0.8, 2),
            "t_inductor_c": round(24.0 + i_out * 0.5, 2),
            "t_ambient_c": None,
            "flags": 256 if True else 0,  # V_OUT_PRESENT = bit 8
            "log_reason": reason,
            "campaign_id": 0,
        }
        sample["flags"] = 256  # V_OUT present
        print(json.dumps(sample), flush=True)
        i += 1
        time.sleep(0.05)


if __name__ == "__main__":
    main()
