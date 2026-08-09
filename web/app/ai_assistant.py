"""
Optional AI helper (SpaceXAI / xAI) for STM32 flash guidance.

Requires env XAI_API_KEY. Never expose the key to the browser.
"""
from __future__ import annotations

import os
from typing import Any


SYSTEM_PROMPT = """Du är EmbedML:s assistent för STM32-programmering och datainsamling.
Projektet använder STM32CubeMX/CubeIDE, Blue Pill (STM32F103) först, schema v1 JSONL @ 115200 USART1.
Temp plan C: MOSFET + induktor (+ ambient senare).
Svara på svenska, konkret och steg-för-steg. Hitta inte på att flash lyckats.
Om användaren har probe-JSON: tolka tools/usb/serial och rekommendera metod.
Nämn BOOT0, ST-Link-pinnar och vanliga Blue Pill USB-problem när relevant.
"""


def ai_status() -> dict[str, Any]:
    key = os.environ.get("XAI_API_KEY") or os.environ.get("xai_api_key")
    return {
        "enabled": bool(key),
        "provider": "SpaceXAI (xAI)",
        "model": os.environ.get("EMBEDML_AI_MODEL", "grok-4.5"),
        "env": "XAI_API_KEY",
        "docs": "https://docs.x.ai",
    }


def ai_chat(message: str, context: dict[str, Any] | None = None) -> dict[str, Any]:
    status = ai_status()
    if not status["enabled"]:
        return {
            "ok": False,
            "error": "AI avstängd. Sätt miljövariabeln XAI_API_KEY (se .env.example) och starta om servern.",
            "status": status,
        }

    try:
        from openai import OpenAI
    except ImportError:
        return {
            "ok": False,
            "error": "Paketet openai saknas. Kör: pip install openai",
            "status": status,
        }

    client = OpenAI(api_key=os.environ["XAI_API_KEY"], base_url="https://api.x.ai/v1")
    user_content = message.strip()
    if context:
        import json

        user_content += "\n\n--- probe/context JSON ---\n" + json.dumps(context, ensure_ascii=False)[:12000]

    model = status["model"]
    # Prefer responses API; fall back to chat.completions for older SDKs
    try:
        resp = client.responses.create(
            model=model,
            input=[
                {"role": "system", "content": SYSTEM_PROMPT},
                {"role": "user", "content": user_content},
            ],
        )
        text = getattr(resp, "output_text", None) or str(resp)
    except Exception:  # noqa: BLE001
        resp = client.chat.completions.create(
            model=model,
            messages=[
                {"role": "system", "content": SYSTEM_PROMPT},
                {"role": "user", "content": user_content},
            ],
        )
        text = resp.choices[0].message.content or ""

    return {"ok": True, "reply": text, "model": model, "status": status}
