# STM32 Blue Pill (F103 / Cortex-M3)

Baseline collection node for EmbedML.

## Hardware

| Item | Connection |
|------|------------|
| Board | STM32F103C8T6 Blue Pill |
| Debug | ST-Link SWDIO / SWCLK / GND / 3V3 |
| UART | USART1 **PA9 TX**, **PA10 RX**, 115200 8N1 |
| USB-TTL | TX←PA9, RX→PA10, GND common (3.3 V logic) |
| LED | PC13 toggles on log TX |

## Build & flash

```bash
cd firmware/boards/bluepill_f103
pio run
pio run -t upload
pio device monitor -b 115200
```

Requires [PlatformIO](https://platformio.org/) and ST-Link (or configure serial upload).

## Modes

| Flag | Meaning |
|------|---------|
| `DEMO_SENSORS=1` (default) | Synthetic ESC-like signals for pipeline test |
| `DEMO_SENSORS=0` | ADC on PA0–PA3 placeholders (calibrate scales) |

Change in `platformio.ini` `build_flags`.

## Identity in JSONL

- `device_id`: `esc-bluepill-01`
- `hw_rev`: `bluepill-f103`
- `fw_rev`: see `FW_REV` in `board_bluepill.c`

## Capture on PC

**Web UI**

```bash
cd web
pip install -r requirements.txt
uvicorn app.main:app --reload --app-dir .
# open http://127.0.0.1:8000
```

**CLI**

```bash
python tools/uart_logger/logger.py COM5 -b 115200
```

## Next boards

See `firmware/targets/README.md` for M4 and M55 path. Keep implementing only `esc_platform.h` per board.
