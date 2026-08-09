# EmbedML

Embedded ML data collection for DC-chopper / electronic speed controllers (fartreglage).

- **Schema v1** JSONL over UART (SD / WiFi / CAN later)
- **Smart log** (heartbeat / delta / burst / fault / trigger)
- **Temp plan C**: MOSFET + inductor now, ambient before vehicle
- **STM32 first**: Blue Pill (Cortex-**M3**), portable port API for **M4** and future **M55**
- **Web UI** for capture, coverage, and session browse

## Quick start (no hardware)

```bash
cd web
pip install -r requirements.txt
uvicorn app.main:app --reload --host 127.0.0.1 --port 8000
```

Open http://127.0.0.1:8000 → **Simulate 3s** → **Coverage**.

## Blue Pill (STM32F103 / M3)

```bash
cd firmware/boards/bluepill_f103
pio run
pio run -t upload
pio device monitor -b 115200
```

Wiring: USB-TTL **PA9=TX**, **PA10=RX**, GND. Default firmware streams **DEMO** synthetic ESC data.

Details: [docs/stm32_bluepill.md](docs/stm32_bluepill.md) · targets: [firmware/targets/README.md](firmware/targets/README.md)

## Repo layout

```
shared/esc_log_schema.h          Shared C schema
firmware/common/                 Smart log + app loop
firmware/port/esc_platform.h     Board API (implement per MCU)
firmware/boards/bluepill_f103/   PlatformIO Blue Pill project
firmware/targets/                M3 / M4 / M55 roadmap
web/                             FastAPI collection UI
tools/uart_logger/               CLI capture tools
docs/                            Schema + board notes
data/raw/                        Captured sessions (gitignored JSONL)
```

## Temperature plan C

| Ch | Field | Status |
|----|--------|--------|
| T1 | `t_mosfet_c` | Required |
| T2 | `t_inductor_c` | Required |
| T3 | `t_ambient_c` | Before vehicle |

## Multi-device

Each board sets `device_id` / `hw_rev` / `fw_rev`. Web and schema support many units; Blue Pill is only the first implementation.

## GitHub

Remote expected: `https://github.com/itoaa/EmbedML` (create if missing).
