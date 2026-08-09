from __future__ import annotations

import json
import threading
import time
from collections import deque
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

from .storage import append_sample_line, new_session_path, write_session_header

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # pragma: no cover
    serial = None
    list_ports = None


@dataclass
class CaptureState:
    running: bool = False
    port: str | None = None
    baud: int = 115200
    device_id: str = "unknown"
    path: Path | None = None
    samples: int = 0
    last_error: str | None = None
    last_sample: dict[str, Any] | None = None
    recent: deque = field(default_factory=lambda: deque(maxlen=100))


class SerialCapture:
    def __init__(self) -> None:
        self.state = CaptureState()
        self._thread: threading.Thread | None = None
        self._stop = threading.Event()
        self._lock = threading.Lock()

    def list_ports(self) -> list[dict[str, str]]:
        if list_ports is None:
            return []
        return [
            {"device": p.device, "description": p.description or ""}
            for p in list_ports.comports()
        ]

    def status(self) -> dict[str, Any]:
        with self._lock:
            s = self.state
            return {
                "running": s.running,
                "port": s.port,
                "baud": s.baud,
                "device_id": s.device_id,
                "path": str(s.path) if s.path else None,
                "samples": s.samples,
                "last_error": s.last_error,
                "last_sample": s.last_sample,
                "recent": list(s.recent),
            }

    def start(self, port: str, baud: int = 115200, device_id: str = "unknown") -> dict[str, Any]:
        if serial is None:
            raise RuntimeError("pyserial not installed")
        with self._lock:
            if self.state.running:
                raise RuntimeError("capture already running")
            self._stop.clear()
            self.state = CaptureState(
                running=True,
                port=port,
                baud=baud,
                device_id=device_id,
            )
            self._thread = threading.Thread(target=self._run, daemon=True)
            self._thread.start()
        return self.status()

    def stop(self) -> dict[str, Any]:
        self._stop.set()
        t = self._thread
        if t and t.is_alive():
            t.join(timeout=3.0)
        with self._lock:
            self.state.running = False
        return self.status()

    def _run(self) -> None:
        assert serial is not None
        ser = None
        try:
            with self._lock:
                port = self.state.port
                baud = self.state.baud
                device_id = self.state.device_id
            ser = serial.Serial(port, baud, timeout=1.0)
            path: Path | None = None
            while not self._stop.is_set():
                raw = ser.readline()
                if not raw:
                    continue
                line = raw.decode("utf-8", errors="replace").strip()
                if not line:
                    continue
                try:
                    obj = json.loads(line)
                except json.JSONDecodeError:
                    continue
                if obj.get("schema") != 1 and obj.get("type") != "session":
                    continue
                if path is None:
                    did = str(obj.get("device_id") or device_id)
                    path = new_session_path(did)
                    write_session_header(
                        path,
                        {
                            "port": port,
                            "baud": baud,
                            "source": "web-serial",
                            "temp_plan": "C",
                        },
                    )
                    with self._lock:
                        self.state.path = path
                        self.state.device_id = did
                if obj.get("type") == "session":
                    continue
                saved = append_sample_line(path, line)
                if not saved:
                    continue
                with self._lock:
                    self.state.samples += 1
                    self.state.last_sample = saved
                    self.state.recent.appendleft(saved)
        except Exception as exc:  # noqa: BLE001
            with self._lock:
                self.state.last_error = str(exc)
                self.state.running = False
        finally:
            if ser is not None:
                try:
                    ser.close()
                except Exception:  # noqa: BLE001
                    pass
            with self._lock:
                self.state.running = False
            time.sleep(0.05)


capture = SerialCapture()
