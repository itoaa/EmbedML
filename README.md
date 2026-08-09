# EmbedML

Embedded ML data collection for DC-chopper / electronic speed controllers (fartreglage).

- **Schema v1** JSONL over UART (SD / WiFi / CAN later)
- **Smart log** (heartbeat / delta / burst / fault / trigger)
- **Temp plan C**: MOSFET + inductor now, ambient before vehicle
- **STM32 first**: Blue Pill (Cortex-**M3**) via **STM32CubeMX + STM32CubeIDE**
- Portable port API for **M4** and future **M55**
- **Web UI** for capture, coverage, and session browse

## Quick start (no hardware)

```bash
cd web
pip install -r requirements.txt
uvicorn app.main:app --reload --host 127.0.0.1 --port 8000
```

Open http://127.0.0.1:8000 → **Simulate 3s** → **Coverage**.

## Blue Pill (STM32F103 / M3) — ST tools only

**Not PlatformIO.** Use STMicroelectronics products:

1. Open `firmware/boards/bluepill_f103/EmbedML_BluePill.ioc` in **STM32CubeMX**
2. Generate code for **STM32CubeIDE**
3. Add App sources + include paths (see board README)
4. Paste `USER CODE` hooks → Build → Flash (ST-Link)

Details: [firmware/boards/bluepill_f103/README.md](firmware/boards/bluepill_f103/README.md) · [docs/stm32_bluepill.md](docs/stm32_bluepill.md)

Wiring: USB-TTL **PA9=TX**, **PA10=RX**, GND. Default **DEMO** synthetic ESC data.

## Control core (product)

Reference architecture for a high-quality DC-chopper ESC:

- **Doc:** [docs/architecture/control_system.md](docs/architecture/control_system.md)
- **Code:** `firmware/control/` (sense → protect → PI → duty) + `esc_runtime`
- Soft sensor + OOD degrade built in; ML is a later plug-in, never sole protection

## Repo layout

```
shared/esc_log_schema.h          Shared C schema
firmware/control/                Supervisor, PI, protect, soft sensor
firmware/common/                 Runtime tick + smart log
firmware/port/esc_platform.h     Board API (+ PWM duty)
firmware/boards/bluepill_f103/   CubeMX .ioc + App/ (CubeIDE)
firmware/targets/                M3 / M4 / M55 roadmap
web/                             FastAPI collection UI
tools/uart_logger/               CLI capture tools
docs/architecture/               Control system design
data/raw/                        Captured sessions (gitignored JSONL)
```

## Temperature plan C

| Ch | Field | Status |
|----|--------|--------|
| T1 | `t_mosfet_c` | Required |
| T2 | `t_inductor_c` | Required |
| T3 | `t_ambient_c` | Before vehicle |

## Multi-device

Each board sets `device_id` / `hw_rev` / `fw_rev`. Web and schema support many units.

## GitHub

https://github.com/itoaa/EmbedML
