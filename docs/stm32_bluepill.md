# STM32 Blue Pill (F103 / Cortex-M3) — CubeMX / CubeIDE

Baseline collection node. **Toolchain: STM32CubeMX + STM32CubeIDE** (not PlatformIO).

## Hardware

| Item | Connection |
|------|------------|
| Board | STM32F103C8T6 Blue Pill |
| Debug | ST-Link SWDIO / SWCLK / GND / 3V3 |
| UART | USART1 **PA9 TX**, **PA10 RX**, 115200 8N1 |
| USB-TTL | TX←PA9, RX→PA10, GND common (3.3 V logic) |
| LED | PC13 toggles on log TX |

## Build & flash (ST tools)

1. Open `firmware/boards/bluepill_f103/EmbedML_BluePill.ioc` in **STM32CubeMX**.
2. **Generate Code** for **STM32CubeIDE**.
3. Add EmbedML include paths + sources (see board `README.md`).
4. Paste USER CODE hooks into `main.c` (`CubeIDE_snippets/main_user_code.c`).
5. Build & run from **STM32CubeIDE** (ST-Link).

Full steps: [firmware/boards/bluepill_f103/README.md](../firmware/boards/bluepill_f103/README.md)

## Modes

| Flag | Meaning |
|------|---------|
| `DEMO_SENSORS=1` (default) | Synthetic ESC-like signals |
| `DEMO_SENSORS=0` | Implement real sensors after enabling peripherals in CubeMX |

Set in `App/Inc/esc_board_config.h` or as a CubeIDE preprocessor define.

## Identity in JSONL

- `device_id`: `esc-bluepill-01`
- `hw_rev`: `bluepill-f103`
- `fw_rev`: see `ESC_FW_REV` in `esc_board_config.h`

## Capture on PC

**Web UI**

```bash
cd web
pip install -r requirements.txt
uvicorn app.main:app --reload --host 127.0.0.1 --port 8000
```

**CLI**

```bash
python tools/uart_logger/logger.py COM5 -b 115200
```

## Architecture

```
CubeMX (.ioc) → Core/ + Drivers/ (generated)
       ↓
main.c USER CODE → EmbedML_Init / EmbedML_Poll
       ↓
App/board_bluepill.c → esc_platform_* (huart1 from Cube)
       ↓
firmware/common (smart log, JSONL schema v1)
```

## Next boards

See `firmware/targets/README.md`. New MCU = new `.ioc` + `App` port only.
