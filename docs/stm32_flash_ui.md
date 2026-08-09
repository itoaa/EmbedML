# Programmera-fliken (STM32)

ESPHome-lik **öppen flash-sida** i EmbedML-webben: auto-detektering, steg-för-steg och valfri AI.

## Öppna

```bash
cd web
pip install -r requirements.txt
python -m uvicorn app.main:app --host 127.0.0.1 --port 8000
```

UI → **Programmera** · API: `GET /api/stm32/probe`

## Vad som detekteras

| Källa | Exempel |
|-------|---------|
| USB (Windows PnP) | ST-Link, DFU, CH340/CP210 serial |
| COM-portar | pyserial |
| CLI-verktyg | STM32CubeProgrammer, OpenOCD, st-flash, CubeIDE |
| Firmwarefiler | `.bin`/`.elf`/`.hex` under `firmware/` och `data/firmware/` |

## Metoder

1. **ST-Link SWD** — rekommenderat Blue Pill  
2. **USB DFU** — BOOT0=1  
3. **UART bootloader** — USART1 + BOOT0=1  
4. **CubeIDE-projekt** — EmbedML `.ioc`  
5. **Web Serial/USB** — utstakad framtid (som ESPHome), ej one-click ännu  

One-click flash (`POST /api/stm32/flash`) fungerar när CLI + ST-Link/DFU finns och `confirm=true`.

## AI (SpaceXAI / xAI)

Ja — **valfritt, redan inkopplat**.

1. Skapa nyckel: https://console.x.ai  
2. Sätt `XAI_API_KEY` (se `.env.example`)  
3. Starta om uvicorn  
4. I Programmera-fliken: chat + snabbknappar  

Backend: `POST /api/ai/chat` skickar meddelande + aktuell probe-JSON till **grok-4.5** (standard).  
Nyckeln stannar **server-side** (aldrig i webbläsarbundlen).

```powershell
$env:XAI_API_KEY = "xai-..."
cd web
python -m uvicorn app.main:app --host 127.0.0.1 --port 8000
```

## Säkerhet

- Flash kräver explicit `confirm=true`  
- Endast repo-relativa firmware-sökvägar  
- AI får probe-kontext, inte din API-nyckel i svaret  
