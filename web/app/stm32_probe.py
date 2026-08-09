"""
STM32 device/tool detection and flash helpers for EmbedML.

Philosophy (open path, ESPHome-like):
- Auto-detect what we *can* do on this PC (tools + USB/serial hints)
- Guide step-by-step when hardware needs ST-Link / boot0 / DFU
- Optionally run host flash tools if installed (never invent binary paths)
"""
from __future__ import annotations

import json
import os
import platform
import re
import shutil
import subprocess
import sys
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import Any


def repo_root() -> Path:
    return Path(__file__).resolve().parents[2]


def firmware_search_roots() -> list[Path]:
    root = repo_root()
    return [
        root / "firmware" / "boards" / "bluepill_f103",
        root / "firmware" / "builds",
        root / "data" / "firmware",
    ]


@dataclass
class ToolInfo:
    name: str
    path: str | None
    available: bool
    notes: str = ""


@dataclass
class UsbHint:
    name: str
    kind: str  # stlink | dfu | serial | other
    detail: str = ""


@dataclass
class FlashMethod:
    id: str
    title: str
    available: bool
    auto: bool
    difficulty: str  # easy | medium | advanced
    summary: str
    steps: list[str] = field(default_factory=list)
    requirements: list[str] = field(default_factory=list)
    command_example: str | None = None


def _which(names: list[str]) -> str | None:
    for n in names:
        p = shutil.which(n)
        if p:
            return p
    # Common Windows install locations
    extra = [
        r"C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe",
        r"C:\Program Files (x86)\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe",
        r"C:\Program Files\STMicroelectronics\STM32CubeIDE\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe",
    ]
    for n in names:
        if n.lower().endswith(".exe") or "STM32" in n:
            for cand in extra:
                if Path(cand).is_file() and Path(cand).name.lower().startswith(
                    n.split(".")[0].lower()[:8]
                ):
                    return cand
    for cand in extra:
        if any(Path(cand).name.lower() == n.lower() for n in names) and Path(cand).is_file():
            return cand
    for cand in extra:
        if Path(cand).is_file():
            return cand
    return None


def find_tools() -> list[ToolInfo]:
    tools: list[ToolInfo] = []

    cube = _which(["STM32_Programmer_CLI", "STM32_Programmer_CLI.exe"])
    tools.append(
        ToolInfo(
            name="STM32CubeProgrammer CLI",
            path=cube,
            available=bool(cube),
            notes="ST:s officiella CLI — bäst för ST-Link och DFU",
        )
    )

    openocd = _which(["openocd", "openocd.exe"])
    tools.append(
        ToolInfo(
            name="OpenOCD",
            path=openocd,
            available=bool(openocd),
            notes="Vanligt med ST-Link: openocd -f interface/stlink.cfg -f target/stm32f1x.cfg",
        )
    )

    stflash = _which(["st-flash", "st-flash.exe"])
    tools.append(
        ToolInfo(
            name="st-flash (stlink tools)",
            path=stflash,
            available=bool(stflash),
            notes="st-flash write firmware.bin 0x08000000",
        )
    )

    cubeide = None
    for p in [
        r"C:\ST\STM32CubeIDE_*",
        r"C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeIDE",
        r"C:\Program Files\STMicroelectronics\STM32CubeIDE",
    ]:
        # lightweight existence check
        parent = Path(p).parent if "*" not in p else Path(p.split("*")[0]).parent
        if parent.is_dir() and any(parent.rglob("STM32CubeIDE.exe")):
            hits = list(parent.rglob("STM32CubeIDE.exe"))
            if hits:
                cubeide = str(hits[0])
                break
    tools.append(
        ToolInfo(
            name="STM32CubeIDE",
            path=cubeide,
            available=bool(cubeide),
            notes="Run/Debug → flash via ST-Link (rekommenderat för Blue Pill bring-up)",
        )
    )

    return tools


def _win_usb_hints() -> list[UsbHint]:
    if platform.system() != "Windows":
        return []
    hints: list[UsbHint] = []
    ps = r"""
    Get-PnpDevice -Status OK -ErrorAction SilentlyContinue |
      Where-Object {
        $_.FriendlyName -match 'ST-Link|STLink|STM|DFU|STMicro|USB Serial|CH340|CP210|FTDI|USB-SERIAL|CDC'
      } |
      Select-Object -First 40 FriendlyName, InstanceId |
      ConvertTo-Json -Compress
    """
    try:
        out = subprocess.check_output(
            ["powershell", "-NoProfile", "-Command", ps],
            text=True,
            timeout=15,
            stderr=subprocess.DEVNULL,
        ).strip()
        if not out:
            return []
        data = json.loads(out)
        if isinstance(data, dict):
            data = [data]
        for row in data:
            name = str(row.get("FriendlyName") or "")
            iid = str(row.get("InstanceId") or "")
            low = name.lower()
            if "st-link" in low or "stlink" in low or "st link" in low:
                kind = "stlink"
            elif "dfu" in low or "bootloader" in low:
                kind = "dfu"
            elif any(x in low for x in ("serial", "ch340", "cp210", "ftdi", "cdc", "uart")):
                kind = "serial"
            elif "stm" in low:
                kind = "other"
            else:
                kind = "other"
            hints.append(UsbHint(name=name, kind=kind, detail=iid[:120]))
    except (subprocess.SubprocessError, json.JSONDecodeError, OSError):
        pass
    return hints


def _serial_ports() -> list[dict[str, str]]:
    try:
        from serial.tools import list_ports
    except ImportError:
        return []
    return [
        {
            "device": p.device,
            "description": p.description or "",
            "hwid": p.hwid or "",
            "vid": f"{p.vid:04x}" if p.vid else "",
            "pid": f"{p.pid:04x}" if p.pid else "",
        }
        for p in list_ports.comports()
    ]


def find_firmware_binaries() -> list[dict[str, Any]]:
    exts = {".bin", ".elf", ".hex"}
    found: list[dict[str, Any]] = []
    for root in firmware_search_roots():
        if not root.is_dir():
            continue
        for path in root.rglob("*"):
            if path.suffix.lower() in exts and path.is_file():
                # skip huge accidental copies
                try:
                    size = path.stat().st_size
                except OSError:
                    continue
                if size > 8 * 1024 * 1024:
                    continue
                rel = path.relative_to(repo_root()).as_posix()
                found.append(
                    {
                        "path": rel,
                        "name": path.name,
                        "size": size,
                        "board_hint": "bluepill_f103" if "bluepill" in rel.lower() else "",
                    }
                )
    found.sort(key=lambda x: x["path"])
    return found[:50]


def build_methods(tools: list[ToolInfo], usb: list[UsbHint], ports: list[dict[str, str]]) -> list[FlashMethod]:
    by_name = {t.name: t for t in tools}
    has_stlink_usb = any(u.kind == "stlink" for u in usb)
    has_dfu = any(u.kind == "dfu" for u in usb)
    has_serial = bool(ports) or any(u.kind == "serial" for u in usb)
    cube = by_name.get("STM32CubeProgrammer CLI")
    openocd = by_name.get("OpenOCD")
    stflash = by_name.get("st-flash (stlink tools)")
    cubeide = by_name.get("STM32CubeIDE")

    methods: list[FlashMethod] = []

    methods.append(
        FlashMethod(
            id="stlink_swd",
            title="ST-Link (SWD) — rekommenderat Blue Pill",
            available=bool(
                has_stlink_usb and (cube and cube.available or openocd and openocd.available or stflash and stflash.available or cubeide and cubeide.available)
            )
            or bool(has_stlink_usb),  # show as partial if probe only
            auto=has_stlink_usb,
            difficulty="easy",
            summary="Programmera via SWDIO/SWCLK. Fungerar även på tom flash. Bäst för labb.",
            requirements=[
                "ST-Link V2 (eller Nucleo som ST-Link)",
                "Kablar: SWDIO, SWCLK, GND, 3V3 (inte 5V till Blue Pill 3V3-pin felaktigt)",
                "STM32CubeIDE, CubeProgrammer, OpenOCD eller st-flash",
            ],
            steps=[
                "Anslut ST-Link: SWDIO→DIO, SWCLK→CLK, GND→GND, 3.3V→3.3V (eller separat matning).",
                "Sätt Blue Pill jumpers: BOOT0=0 (normal start efter flash).",
                "Öppna STM32CubeIDE → Run, eller CubeProgrammer → Connect (ST-Link) → Download.",
                "Alternativ CLI: st-flash write firmware.bin 0x08000000",
                "Alternativ OpenOCD: openocd -f interface/stlink.cfg -f target/stm32f1x.cfg -c \"program firmware.elf verify reset exit\"",
                "Efter flash: USB-TTL på PA9/PA10 @ 115200 för EmbedML JSONL.",
            ],
            command_example="st-flash write firmware.bin 0x08000000",
        )
    )

    methods.append(
        FlashMethod(
            id="usb_dfu",
            title="USB DFU (system bootloader)",
            available=has_dfu or bool(cube and cube.available),
            auto=has_dfu,
            difficulty="medium",
            summary="STM32 i DFU-läge över USB. Kräver att MCU går in i bootloader (BOOT0=1).",
            requirements=[
                "USB-kabel till Blue Pill USB (många billiga Blue Pill saknar rätt pull-up — kan kräva 1.5k)",
                "BOOT0=1, reset, flash, sedan BOOT0=0",
                "STM32CubeProgrammer (DFU mode) eller dfu-util",
            ],
            steps=[
                "Sätt BOOT0-jumper till 1 (high).",
                "Tryck RESET (eller power-cycle).",
                "Windows: kolla Enhetshanteraren efter 'STM Device in DFU Mode'.",
                "CubeProgrammer → USB → Connect → Open file → Download.",
                "Sätt BOOT0 tillbaka till 0 och reset — appen startar.",
            ],
            command_example='STM32_Programmer_CLI -c port=USB1 -w firmware.bin 0x08000000 -v -rst',
        )
    )

    methods.append(
        FlashMethod(
            id="uart_bootloader",
            title="UART bootloader (USART1)",
            available=has_serial,
            auto=False,
            difficulty="medium",
            summary="ROM-bootloader på USART1 (PA9/PA10). Bra utan ST-Link om USB-DFU strular.",
            requirements=[
                "USB-TTL 3.3V (TX←PA9, RX→PA10, GND)",
                "BOOT0=1 under flash",
                "stm32flash eller CubeProgrammer UART",
            ],
            steps=[
                "Anslut USB-TTL: TX till PA9, RX till PA10, GND gemensam (3.3V logik).",
                "BOOT0=1, tryck RESET.",
                "Identifiera COM-port i EmbedML Capture-fliken.",
                "stm32flash -w firmware.bin -v -g 0x0 COMx  (Linux/mac) eller CubeProgrammer UART.",
                "BOOT0=0, reset, öppna serial 115200 för logg.",
            ],
            command_example="stm32flash -w firmware.bin -v -g 0x0 COM5",
        )
    )

    methods.append(
        FlashMethod(
            id="cubeide_project",
            title="STM32CubeIDE (EmbedML .ioc-projekt)",
            available=bool(cubeide and cubeide.available),
            auto=False,
            difficulty="easy",
            summary="Officiell EmbedML-väg: generera från .ioc, bygg, flash via IDE.",
            requirements=[
                "STM32CubeMX + STM32CubeIDE",
                "ST-Link",
                "Repo: firmware/boards/bluepill_f103/EmbedML_BluePill.ioc",
            ],
            steps=[
                "Öppna EmbedML_BluePill.ioc i CubeMX → Generate Code (CubeIDE).",
                "Lägg till App-källor + include paths (se board README).",
                "Klistra USER CODE i main.c (EmbedML_Init / Poll).",
                "Build → Run (ST-Link).",
                "Öppna EmbedML web → Capture → välj COM → Start.",
            ],
            command_example=None,
        )
    )

    methods.append(
        FlashMethod(
            id="web_serial_future",
            title="Web Serial / WebUSB (framtid)",
            available=False,
            auto=False,
            difficulty="advanced",
            summary="Som ESPHome Web Serial, men STM32 saknar en enda standard i webbläsaren. Vi planerar WebUSB DFU + host-agent.",
            requirements=[
                "Chromium-baserad webbläsare",
                "DFU-enhet eller host-bridge",
            ],
            steps=[
                "Idag: använd host-verktyg (CubeProgrammer / ST-Link) via denna guide.",
                "Nästa steg i EmbedML: WebUSB DFU-modul + valfri lokal flash-agent.",
                "ESPHome-lik one-click kommer när DFU/ST-Link bridge är stabil på Windows.",
            ],
            command_example=None,
        )
    )

    # Mark available more honestly for stlink when only USB seen
    for m in methods:
        if m.id == "stlink_swd" and has_stlink_usb:
            m.available = True
            m.auto = True
        if m.id == "usb_dfu" and has_dfu:
            m.available = True
            m.auto = True
    return methods


def probe() -> dict[str, Any]:
    tools = find_tools()
    usb = _win_usb_hints()
    ports = _serial_ports()
    methods = build_methods(tools, usb, ports)
    firmware = find_firmware_binaries()

    recommended = None
    for m in methods:
        if m.auto and m.available:
            recommended = m.id
            break
    if not recommended:
        for m in methods:
            if m.id == "stlink_swd":
                recommended = m.id
                break

    return {
        "platform": platform.system(),
        "machine": platform.machine(),
        "python": sys.version.split()[0],
        "tools": [asdict(t) for t in tools],
        "usb_hints": [asdict(u) for u in usb],
        "serial_ports": ports,
        "methods": [asdict(m) for m in methods],
        "firmware_files": firmware,
        "recommended_method": recommended,
        "bluepill_wiring": {
            "stlink": {
                "SWDIO": "SWDIO / DIO",
                "SWCLK": "SWCLK / CLK",
                "GND": "GND",
                "3V3": "3.3V (kontrollera spänning)",
            },
            "uart_log": {
                "PA9": "USART1 TX → USB-TTL RX",
                "PA10": "USART1 RX → USB-TTL TX",
                "GND": "GND",
                "baud": 115200,
            },
            "boot": {
                "BOOT0_0": "Normal app start",
                "BOOT0_1": "System bootloader (DFU/UART flash)",
            },
        },
        "notes": [
            "Vanlig Blue Pill flashas säkrast med ST-Link (SWD), inte 'bara USB'.",
            "Många Blue Pill har felaktig USB pull-up — DFU kan saknas tills hårdvaran lagats.",
            "Efter flash: demo-firmware pratar JSONL @ 115200 på USART1.",
        ],
    }


def run_flash(
    method_id: str,
    firmware_rel: str,
    port: str | None = None,
) -> dict[str, Any]:
    """
    Attempt host-side flash. Only known tools + repo-relative firmware paths.
    Returns command output; does not claim success without tool confirmation.
    """
    root = repo_root().resolve()
    fw = (root / firmware_rel).resolve()
    if not str(fw).startswith(str(root)) or not fw.is_file():
        raise ValueError("Ogiltig firmware-sökväg")
    if fw.suffix.lower() not in {".bin", ".elf", ".hex"}:
        raise ValueError("Endast .bin/.elf/.hex")

    tools = {t.name: t for t in find_tools()}
    log: list[str] = []

    if method_id == "stlink_swd":
        st = tools.get("st-flash (stlink tools)")
        cube = tools.get("STM32CubeProgrammer CLI")
        ocd = tools.get("OpenOCD")
        if st and st.available and fw.suffix.lower() == ".bin":
            cmd = [st.path, "write", str(fw), "0x08000000"]
        elif cube and cube.available:
            cmd = [
                cube.path,
                "-c",
                "port=SWD",
                "-w",
                str(fw),
                "0x08000000",
                "-v",
                "-rst",
            ]
        elif ocd and ocd.available and fw.suffix.lower() in {".elf", ".bin"}:
            cfg = f'program "{fw.as_posix()}" verify reset exit'
            if fw.suffix.lower() == ".bin":
                cfg = f'program "{fw.as_posix()}" 0x08000000 verify reset exit'
            cmd = [
                ocd.path,
                "-f",
                "interface/stlink.cfg",
                "-f",
                "target/stm32f1x.cfg",
                "-c",
                "init",
                "-c",
                cfg,
            ]
        else:
            raise RuntimeError(
                "Inget flash-verktyg hittades. Installera STM32CubeProgrammer, st-flash eller OpenOCD."
            )
    elif method_id == "usb_dfu":
        cube = tools.get("STM32CubeProgrammer CLI")
        if not cube or not cube.available:
            raise RuntimeError("USB DFU kräver STM32CubeProgrammer CLI")
        cmd = [
            cube.path,
            "-c",
            "port=USB1",
            "-w",
            str(fw),
            "0x08000000",
            "-v",
            "-rst",
        ]
    else:
        raise RuntimeError(
            f"Metod '{method_id}' stöds inte för one-click än — följ steg-för-steg i UI."
        )

    log.append(" ".join(cmd))
    try:
        proc = subprocess.run(
            cmd,
            capture_output=True,
            text=True,
            timeout=120,
            cwd=str(fw.parent),
        )
        return {
            "ok": proc.returncode == 0,
            "returncode": proc.returncode,
            "cmd": cmd,
            "stdout": (proc.stdout or "")[-8000:],
            "stderr": (proc.stderr or "")[-8000:],
        }
    except subprocess.TimeoutExpired as exc:
        raise RuntimeError("Flash timeout (120s)") from exc
    except FileNotFoundError as exc:
        raise RuntimeError(f"Verktyg saknas: {exc}") from exc
