from __future__ import annotations

import json
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Iterator


def repo_root() -> Path:
    return Path(__file__).resolve().parents[2]


def raw_root() -> Path:
    p = repo_root() / "data" / "raw"
    p.mkdir(parents=True, exist_ok=True)
    return p


def list_sessions() -> list[dict[str, Any]]:
    sessions: list[dict[str, Any]] = []
    root = raw_root()
    for path in sorted(root.rglob("*_schema1.jsonl"), reverse=True):
        rel = path.relative_to(root).as_posix()
        try:
            size = path.stat().st_size
            n = count_samples(path)
        except OSError:
            size, n = 0, 0
        sessions.append(
            {
                "id": rel,
                "path": str(path),
                "device_id": path.parent.name,
                "name": path.name,
                "bytes": size,
                "samples": n,
            }
        )
    return sessions


def count_samples(path: Path) -> int:
    n = 0
    with path.open(encoding="utf-8-sig") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                continue
            if obj.get("schema") == 1:
                n += 1
    return n


def iter_samples(path: Path) -> Iterator[dict[str, Any]]:
    with path.open(encoding="utf-8-sig") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError:
                continue
            if obj.get("type") == "session":
                continue
            if obj.get("schema") == 1:
                yield obj


def new_session_path(device_id: str) -> Path:
    safe = "".join(c if c.isalnum() or c in "-_" else "_" for c in device_id) or "unknown"
    stamp = datetime.now(timezone.utc).strftime("%Y%m%d_%H%M%S")
    folder = raw_root() / safe
    folder.mkdir(parents=True, exist_ok=True)
    return folder / f"{stamp}_schema1.jsonl"


def write_session_header(path: Path, meta: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    header = {
        "type": "session",
        "schema": 1,
        "started_utc": datetime.now(timezone.utc).isoformat(),
        **meta,
    }
    with path.open("a", encoding="utf-8") as f:
        f.write(json.dumps(header, ensure_ascii=False) + "\n")


def append_sample_line(path: Path, line: str) -> dict[str, Any] | None:
    line = line.strip()
    if not line:
        return None
    try:
        obj = json.loads(line)
    except json.JSONDecodeError:
        return None
    with path.open("a", encoding="utf-8") as f:
        f.write(json.dumps(obj, ensure_ascii=False) + "\n")
    return obj
