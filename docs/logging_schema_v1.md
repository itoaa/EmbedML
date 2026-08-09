# ESC Data Logging Schema v1

Frozen contract for DC-chopper data collection on STM32 / ESP32.
Same payload over UART (lab), SD, WiFi, or CAN gateway.

## Goals

- Train soft sensors / coverage analysis later
- Multi-device (not limited to one unit)
- Smart logging: avoid idle spam, keep corners and transients
- Temperature plan **C**: MOSFET + inductor now; ambient as 3rd channel before vehicle

## Temperature map (plan C)

| Field | Channel | Status |
|-------|---------|--------|
| `t_mosfet_c` | T1 power-stage hotspot | Required |
| `t_inductor_c` | T2 inductor / magnetics | Required |
| `t_ambient_c` | T3 chassis / local ambient | Optional now; add before vehicle |

If ambient is missing, encode as `null` (JSON) or NaN bit in flags (binary).

## Sample record (logical fields)

| Field | Type | Unit | Required | Notes |
|-------|------|------|----------|-------|
| `schema` | u16 | — | yes | Always `1` for this version |
| `ts_ms` | u32 | ms | yes | Monotonic uptime (wrap OK) |
| `device_id` | string/u32 | — | yes | Stable per unit |
| `hw_rev` | string | — | yes | PCB / BOM revision |
| `fw_rev` | string | — | yes | Firmware version |
| `v_in_v` | f32 | V | yes | Supply / battery |
| `i_in_a` | f32 | A | no | Prefer before vehicle |
| `v_out_v` | f32 | V | no | Motor / load voltage if measured |
| `i_out_a` | f32 | A | yes | Ground truth for soft sensor |
| `i_out_sensor` | enum | — | yes | `shunt` \| `hall` |
| `duty` | f32 | 0–1 | yes | Actual PWM duty |
| `rpm` | f32 | rpm | yes | Speed |
| `setpoint` | f32 | 0–1 | yes | Command / pedal |
| `enable` | bool | — | yes | Power stage enabled |
| `dir` | i8 | — | yes | `-1`, `0`, `+1` |
| `t_mosfet_c` | f32 | °C | yes | |
| `t_inductor_c` | f32 | °C | yes | |
| `t_ambient_c` | f32 | °C | no | |
| `flags` | u32 | bitmask | yes | See below |
| `log_reason` | enum | — | yes | Why this sample exists |
| `campaign_id` | u16 | — | yes | `0` = none |

### `i_out_sensor`

| Value | Meaning |
|-------|---------|
| `0` / `shunt` | Low-side or inline shunt |
| `1` / `hall` | Hall-effect current sensor |

### `log_reason`

| Value | Name | When |
|-------|------|------|
| `0` | `heartbeat` | Periodic while quiet |
| `1` | `delta` | Signal changed past threshold |
| `2` | `burst` | Short high-rate window after step/fault edge |
| `3` | `trigger` | Campaign / missing-coverage rule hit |
| `4` | `fault` | Fault or protection event |

### `flags` bitmasks

| Bit | Name | Meaning |
|-----|------|---------|
| 0 | `FAULT` | Any fault latched |
| 1 | `LIMIT_ACTIVE` | Current/power/thermal limit active |
| 2 | `I_OUT_FAIL` | Output current sense invalid |
| 3 | `I_IN_FAIL` | Input current sense invalid |
| 4 | `V_IN_FAIL` | Supply sense invalid |
| 5 | `TEMP_FAIL` | One or more temp channels invalid |
| 6 | `OOD` | Host/policy marked out-of-domain (optional) |
| 7 | `I_IN_PRESENT` | `i_in_a` field is valid |
| 8 | `V_OUT_PRESENT` | `v_out_v` field is valid |
| 9 | `T_AMBIENT_PRESENT` | `t_ambient_c` field is valid |

## JSONL wire format (UART lab default)

One JSON object per line, UTF-8, no pretty-print.

```json
{"schema":1,"ts_ms":12045,"device_id":"esc-lab-01","hw_rev":"a0","fw_rev":"0.1.0","v_in_v":12.41,"i_in_a":null,"v_out_v":7.2,"i_out_a":22.5,"i_out_sensor":"shunt","duty":0.58,"rpm":1840.0,"setpoint":0.6,"enable":true,"dir":1,"t_mosfet_c":47.2,"t_inductor_c":39.1,"t_ambient_c":null,"flags":256,"log_reason":"delta","campaign_id":0}
```

Rules:

- Missing optional floats → `null`
- Booleans → `true`/`false`
- Enums as strings in JSONL for readability
- Present-bits in `flags` must match non-null optionals

## Binary layout (optional, same semantics)

Packed little-endian struct `EscLogSampleV1` in `shared/esc_log_schema.h`.
Use for SD / CAN gateway / higher rate. CRC16 optional trailer on storage frames.

## Smart log policy (defaults)

Tunable; values are starting points for lab.

| Mode | Default |
|------|---------|
| Control / sense loop | Application-defined (e.g. 1–10 kHz) |
| Log evaluate period | 100 Hz (`10 ms`) |
| Heartbeat while quiet | 1 Hz |
| Burst duration | 200 ms at evaluate rate |
| Quiet if | `\|i_out\| < 0.2 A` AND `\|duty\| < 0.02` AND `\|setpoint\| < 0.02` |

Delta thresholds (log if any exceeded since last log):

| Signal | Threshold |
|--------|-----------|
| `duty` | 0.01 (1 %) |
| `setpoint` | 0.02 |
| `i_out_a` | 0.15 A |
| `i_in_a` | 0.15 A (if present) |
| `v_in_v` | 0.05 V |
| `v_out_v` | 0.10 V (if present) |
| `rpm` | 30 rpm |
| `t_mosfet_c` | 0.5 °C |
| `t_inductor_c` | 0.5 °C |
| `t_ambient_c` | 0.5 °C (if present) |
| `enable` / `dir` / `flags` fault bits | any change → log |

Always log immediately on:

- rising fault
- campaign trigger match (with optional per-campaign rate limit later)

## Coverage scenarios (analysis side)

Minimum corners to track counts for:

1. Cold start max: low temps + high setpoint + rpm rising  
2. Hot max: high `t_mosfet_c` + high load  
3. Low `v_in_v` + load  
4. High rpm, low current  
5. Low rpm, high current (careful in lab)  
6. Setpoint step 0 → high (transient windows)

## File naming (host)

```
data/raw/{device_id}/{YYYYMMDD_HHMMSS}_schema1.jsonl
```

Session header line optional (JSON with `"type":"session"`); samples use `"schema":1`.

## Versioning

- Breaking field meaning → bump `schema` to 2  
- New optional fields with default/absent → may stay v1 if documented and flags cover presence  
- Never reuse enum integers for new meanings
