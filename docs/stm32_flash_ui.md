# Programmera-fliken

Enkel statusvy: visar **om något detekterats** (ST-Link, DFU, COM-port).  
Själva flashen görs i **STM32CubeIDE** / **CubeProgrammer** — inte i webben.

## I UI

1. **Detekterad enhet** — lista + kort status  
2. **Länkar** — hur man flashar om enheten saknas  

## Rekommenderad flash (Blue Pill)

1. [Blue Pill README](../firmware/boards/bluepill_f103/README.md) — CubeMX → CubeIDE → ST-Link  
2. [Blue Pill docs](stm32_bluepill.md) — pinnar, UART 115200  
3. [STM32CubeIDE](https://www.st.com/en/development-tools/stm32cubeide.html)  
4. [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html)  

Efter flash: **Capture** @ 115200.

## API (valfritt)

`GET /api/stm32/probe` används av fliken för detektion.  
One-click flash och AI är **inte** exponerade i UI längre (backend kan finnas kvar för senare).
