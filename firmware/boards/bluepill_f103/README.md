# Blue Pill — STM32CubeMX / STM32CubeIDE

**No PlatformIO.** This board package is for ST tools only:

| Tool | Role |
|------|------|
| [STM32CubeMX](https://www.st.com/en/development-tools/stm32cubemx.html) | Open `.ioc`, configure pins, **Generate Code** |
| [STM32CubeIDE](https://www.st.com/en/development-tools/stm32cubeide.html) | Build, flash (ST-Link), debug |
| STM32CubeProgrammer (optional) | Flash `.elf` / `.bin` |

MCU: **STM32F103C8Tx** (Blue Pill), Cortex-M3.

## Pinout (configured in `.ioc`)

| Function | Pin |
|----------|-----|
| USART1 TX | PA9 |
| USART1 RX | PA10 |
| LED (active low) | PC13 |
| SWD | PA13 / PA14 |
| HSE 8 MHz | PD0 / PD1 (Blue Pill crystal) |

UART: **115200 8N1**.

## First-time setup

### 1. Generate the Cube project

1. Install **STM32CubeMX** and **STM32CubeIDE**.
2. Open `EmbedML_BluePill.ioc` in CubeMX.
3. **Project Manager**:
   - Project Name: `EmbedML_BluePill`
   - Toolchain / IDE: **STM32CubeIDE**
   - Location: this folder (`firmware/boards/bluepill_f103`)
4. Ensure **USART1**, **PC13**, **SYS → Serial Wire**, clock tree ~72 MHz.
5. Click **GENERATE CODE**.
6. Open the project in **STM32CubeIDE** when prompted.

> CubeMX creates `Core/`, `Drivers/`, `.project`, etc. Those generated trees are **not** fully committed (large HAL copy). Re-generate on each machine / after `.ioc` changes.

### 2. Add EmbedML sources

In CubeIDE, add include paths and sources listed in  
`CubeIDE_snippets/include_and_sources.txt`.

Typical includes:

- `App/Inc`
- `../../../shared`
- `../../../common`
- `../../../port`

Typical sources:

- `App/Src/board_bluepill.c`
- `App/Src/embedml_app.c`
- `../../../common/esc_smart_log.c`
- `../../../common/esc_app.c`

### 3. Hook `main.c` (USER CODE only)

Paste from `CubeIDE_snippets/main_user_code.c` into the generated `Core/Src/main.c`:

```c
/* USER CODE BEGIN Includes */
#include "embedml_app.h"
/* USER CODE END Includes */

/* USER CODE BEGIN 2 */
  EmbedML_Init();
/* USER CODE END 2 */

/* inside while(1), USER CODE BEGIN WHILE / 3 */
  uint32_t last_poll = 0;
  while (1) {
    uint32_t now = HAL_GetTick();
    if ((now - last_poll) >= 10U) {
      last_poll = now;
      EmbedML_Poll();
    }
  }
```

Keep edits inside `USER CODE` blocks so **regenerate** does not wipe them (`KeepUserCode=true` in `.ioc`).

### 4. Build & flash

- CubeIDE: hammer **Build**, then **Run** with ST-Link.
- USB-TTL to PA9/PA10/GND → web UI or serial monitor at 115200.

## Application layout (owned by EmbedML, safe to edit)

```
App/
  Inc/esc_board_config.h   DEMO_SENSORS, device_id, LED pin
  Inc/embedml_app.h
  Src/embedml_app.c        EmbedML_Init / Poll
  Src/board_bluepill.c     esc_platform_* using Cube huart1
EmbedML_BluePill.ioc       CubeMX project
CubeIDE_snippets/          paste helpers for main.c
```

Shared (repo root relative):

```
firmware/common/     smart log + esc_app
firmware/port/       esc_platform.h
shared/              schema v1
```

## Demo vs real sensors

| Define | Behavior |
|--------|----------|
| `DEMO_SENSORS=1` (default in `esc_board_config.h`) | Synthetic ESC JSONL for bring-up |
| `DEMO_SENSORS=0` | Stub `esc_read_sensors` — enable ADC/TIM in CubeMX and implement scaling |

## Clock note

`.ioc` expects **8 MHz HSE** (typical Blue Pill). If your board has no crystal, open CubeMX → RCC → use **HSI** + PLL and regenerate.

## Next STM32 targets

Same pattern for M4 / M55: new `.ioc` + `App/` implementing `esc_platform.h`. See `firmware/targets/README.md`.
