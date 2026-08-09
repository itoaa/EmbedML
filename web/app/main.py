from __future__ import annotations

import json
from pathlib import Path
from typing import Any

from fastapi import FastAPI, File, HTTPException, UploadFile
from fastapi.responses import FileResponse
from fastapi.staticfiles import StaticFiles
from pydantic import BaseModel, Field

from .ai_assistant import ai_chat, ai_status
from .coverage import summarize_file
from .serial_worker import capture
from .stm32_probe import probe as stm32_probe, run_flash
from .storage import list_sessions, new_session_path, raw_root, write_session_header

app = FastAPI(title="EmbedML Collection", version="0.3.0")

STATIC = Path(__file__).resolve().parent.parent / "static"
if STATIC.is_dir():
    app.mount("/static", StaticFiles(directory=str(STATIC)), name="static")


class StartCapture(BaseModel):
    port: str
    baud: int = 115200
    device_id: str = "unknown"


class SimulateBody(BaseModel):
    seconds: float = Field(default=3.0, ge=0.5, le=30.0)
    device_id: str = "esc-sim-web"


@app.get("/")
def index() -> FileResponse:
    index_path = STATIC / "index.html"
    if not index_path.is_file():
        raise HTTPException(404, "UI not found")
    return FileResponse(index_path)


@app.get("/api/health")
def health() -> dict[str, Any]:
    return {
        "ok": True,
        "schema": 1,
        "temp_plan": "C",
        "version": "0.3.0",
        "targets": ["bluepill_f103(M3)", "stm32_m4(planned)", "stm32_m55(future)"],
        "ai": ai_status(),
    }


@app.get("/api/stm32/probe")
def api_stm32_probe() -> dict[str, Any]:
    """Detect tools, USB hints, serial ports, flash methods, firmware files."""
    return stm32_probe()


class FlashBody(BaseModel):
    method_id: str = Field(..., description="stlink_swd | usb_dfu | ...")
    firmware_path: str = Field(..., description="Repo-relative path to .bin/.elf/.hex")
    port: str | None = None
    confirm: bool = False


@app.post("/api/stm32/flash")
def api_stm32_flash(body: FlashBody) -> dict[str, Any]:
    if not body.confirm:
        raise HTTPException(400, "Sätt confirm=true för att bekräfta flash (skriver till enheten).")
    try:
        return run_flash(body.method_id, body.firmware_path, body.port)
    except ValueError as exc:
        raise HTTPException(400, str(exc)) from exc
    except RuntimeError as exc:
        raise HTTPException(400, str(exc)) from exc


@app.get("/api/ai/status")
def api_ai_status() -> dict[str, Any]:
    return ai_status()


class AiChatBody(BaseModel):
    message: str = Field(..., min_length=1, max_length=8000)
    include_probe: bool = True


@app.post("/api/ai/chat")
def api_ai_chat(body: AiChatBody) -> dict[str, Any]:
    ctx = stm32_probe() if body.include_probe else None
    result = ai_chat(body.message, ctx)
    if not result.get("ok"):
        # 503 when disabled — UI can still show the message
        raise HTTPException(503, result.get("error") or "AI unavailable")
    return result


@app.get("/api/ports")
def ports() -> dict[str, Any]:
    return {"ports": capture.list_ports()}


@app.get("/api/capture")
def capture_status() -> dict[str, Any]:
    return capture.status()


@app.post("/api/capture/start")
def capture_start(body: StartCapture) -> dict[str, Any]:
    try:
        return capture.start(body.port, body.baud, body.device_id)
    except Exception as exc:  # noqa: BLE001
        raise HTTPException(400, str(exc)) from exc


@app.post("/api/capture/stop")
def capture_stop() -> dict[str, Any]:
    return capture.stop()


@app.get("/api/sessions")
def sessions() -> dict[str, Any]:
    return {"sessions": list_sessions()}


@app.get("/api/sessions/{session_id:path}/coverage")
def session_coverage(session_id: str) -> dict[str, Any]:
    path = _resolve_session(session_id)
    return summarize_file(path)


@app.get("/api/sessions/{session_id:path}/raw")
def session_raw(session_id: str, limit: int = 200) -> dict[str, Any]:
    path = _resolve_session(session_id)
    lines: list[dict[str, Any]] = []
    with path.open(encoding="utf-8-sig") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                continue
            lines.append(obj)
            if len(lines) >= limit:
                break
    return {"path": str(path), "lines": lines}


@app.post("/api/upload")
async def upload(file: UploadFile = File(...), device_id: str = "upload") -> dict[str, Any]:
    path = new_session_path(device_id)
    write_session_header(path, {"source": "upload", "filename": file.filename})
    raw = await file.read()
    text = raw.decode("utf-8-sig", errors="replace")
    n = 0
    with path.open("a", encoding="utf-8") as out:
        for line in text.splitlines():
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                continue
            if obj.get("schema") != 1:
                continue
            out.write(json.dumps(obj, ensure_ascii=False) + "\n")
            n += 1
    return {"path": str(path.relative_to(raw_root())), "samples": n}


@app.post("/api/simulate")
def simulate(body: SimulateBody) -> dict[str, Any]:
    """Generate synthetic schema v1 samples without MCU (pipeline test)."""
    import math
    import time

    path = new_session_path(body.device_id)
    write_session_header(path, {"source": "web-simulate", "temp_plan": "C"})
    t0 = time.time()
    n = 0
    i = 0
    with path.open("a", encoding="utf-8") as f:
        while (time.time() - t0) < body.seconds:
            t_ms = int((time.time() - t0) * 1000)
            phase = i / 50.0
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
                "device_id": body.device_id,
                "hw_rev": "sim",
                "fw_rev": "0.2.0-sim",
                "v_in_v": round(12.6 - 0.1 * (i_out / 20.0), 4),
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
                "flags": 256,
                "log_reason": reason,
                "campaign_id": 0,
            }
            f.write(json.dumps(sample) + "\n")
            n += 1
            i += 1
            time.sleep(0.02)
    rel = path.relative_to(raw_root()).as_posix()
    return {"path": rel, "samples": n}


def _resolve_session(session_id: str) -> Path:
    # prevent path escape
    candidate = (raw_root() / session_id).resolve()
    root = raw_root().resolve()
    if not str(candidate).startswith(str(root)) or not candidate.is_file():
        raise HTTPException(404, f"session not found: {session_id}")
    return candidate
