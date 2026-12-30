#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""BananaDeck PC agent — stream PC status and QQ / Discord notifications to a
BananaOS handheld (RG DS Plus).

    python bananadeck_pc.py                 # run in the foreground
    python bananadeck_pc.py --demo          # fake data + fake messages
    python bananadeck_pc.py --once          # print one telemetry snapshot

Dependencies (all optional, the agent degrades gracefully):
    psutil      CPU / RAM / network / uptime       pip install psutil
    pywinrt     Windows notification mirroring     pip install -r requirements.txt
                (winrt-runtime + winrt-Windows.UI.Notifications.Management ...)

    Windows 11/10 also needs "通知访问权限" (Settings > Privacy & security >
    Notifications) granted to python.exe for QQ / Discord messages to be mirrored;
    the agent calls request_access_async() on first run.

LAN protocol: newline-delimited JSON.
    UDP 47820   discovery ("who" -> beacon every 2 s)
    TCP 47821   hello / welcome, then a state snapshot every second and
                notify events as they arrive.
"""
from __future__ import annotations

import argparse
import asyncio
import ctypes
import ipaddress
import json
import math
import os
import platform
import queue
import random
import socket
import subprocess
import sys
import threading
import time
from datetime import datetime
from typing import Any

APP = "bananadeck"
PROTO = 1
VERSION = "1.0.3"
DEFAULT_TCP_PORT = 47821
DEFAULT_DISCO_PORT = 47820
MAX_LINE = 1 << 20

try:
    import psutil  # type: ignore
except Exception:
    psutil = None

IS_WIN = os.name == "nt"


# --------------------------------------------------------------------------- UI language

def _detect_lang() -> str:
    """Follow the system default UI language (Chinese / English).

    BANANADECK_LANG=zh|en overrides the auto-detection."""
    v = (os.environ.get("BANANADECK_LANG") or "").strip().lower()
    if v.startswith("en"):
        return "en"
    if v.startswith("zh"):
        return "zh"
    if IS_WIN:
        try:
            lang_id = ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3FF
            return "zh" if lang_id == 0x04 else "en"
        except Exception:
            pass
    lang = (os.environ.get("LC_ALL") or os.environ.get("LANG") or "").lower()
    if lang.startswith("zh") or not lang:
        return "zh"
    if lang.startswith("en"):
        return "en"
    return "en"


UI_LANG = _detect_lang()


def T(zh: str, en: str) -> str:
    return en if UI_LANG == "en" else zh


def log(msg: str) -> None:
    print("[%s] %s" % (datetime.now().strftime("%H:%M:%S"), msg), flush=True)


def rnd(v: Any, n: int = 1) -> Any:
    try:
        v = float(v)
        if not math.isfinite(v):
            return None
        return round(v, n)
    except Exception:
        return None


# --------------------------------------------------------------------------- GPU


class NvidiaSmi:
    """Best-effort NVIDIA GPU sampler through nvidia-smi (no DLL deps)."""

    QUERY = "name,utilization.gpu,temperature.gpu,memory.used,memory.total"

    def __init__(self) -> None:
        self.ok = False
        self.name = ""
        self._last = 0.0
        self._cached: dict[str, Any] = {}
        try:
            flags = 0x08000000 if IS_WIN else 0  # CREATE_NO_WINDOW
            r = subprocess.run(
                ["nvidia-smi", "--query-gpu=" + self.QUERY,
                 "--format=csv,noheader,nounits"],
                capture_output=True, text=True, timeout=3, creationflags=flags)
            if r.returncode == 0 and r.stdout.strip():
                self.ok = True
                self.name = r.stdout.strip().splitlines()[0].split(",")[0].strip()
        except Exception:
            self.ok = False

    def sample(self) -> dict[str, Any]:
        now = time.monotonic()
        if not self.ok:
            return {"name": "", "pct": None, "temp": None, "used": None,
                    "total": None, "mem_pct": None}
        if now - self._last < 0.7 and self._cached:
            return dict(self._cached)
        self._last = now
        try:
            flags = 0x08000000 if IS_WIN else 0
            r = subprocess.run(
                ["nvidia-smi", "--query-gpu=" + self.QUERY,
                 "--format=csv,noheader,nounits"],
                capture_output=True, text=True, timeout=3, creationflags=flags)
            if r.returncode != 0 or not r.stdout.strip():
                return dict(self._cached) if self._cached else {
                    "name": self.name, "pct": None, "temp": None,
                    "used": None, "total": None, "mem_pct": None}
            parts = [p.strip() for p in r.stdout.strip().splitlines()[0].split(",")]
            if len(parts) < 5:
                return dict(self._cached) if self._cached else {
                    "name": self.name, "pct": None, "temp": None,
                    "used": None, "total": None, "mem_pct": None}
            name, util, temp, used, total = parts[0], parts[1], parts[2], parts[3], parts[4]
            used_b = int(float(used) * 1024 * 1024) if used not in ("[N/A]", "N/A") else None
            total_b = int(float(total) * 1024 * 1024) if total not in ("[N/A]", "N/A") else None
            self._cached = {
                "name": name or self.name,
                "pct": rnd(util),
                "temp": rnd(temp),
                "used": used_b,
                "total": total_b,
                "mem_pct": rnd(100.0 * used_b / total_b) if used_b is not None and total_b else None,
            }
        except Exception:
            pass
        return dict(self._cached) if self._cached else {
            "name": self.name, "pct": None, "temp": None,
            "used": None, "total": None, "mem_pct": None}


# --------------------------------------------------------------------------- CPU temperature


class CpuTempReader:
    """Windows CPU temperature through the bundled LibreHardwareMonitorLib.

    psutil only implements `sensors_temperatures()` on Linux/macOS, so on
    Windows `cpu.temp` stayed None and the handheld showed "--°C". The DLLs in
    `lhm/` (next to this script or bundled into BananaDeck-PC.exe) read the CPU
    package sensor via PawnIO / WinRing0 when the PC has the driver installed;
    any missing module / driver just keeps returning None.
    """

    PREFER = ("Package", "Tctl", "Tdie", "Tccd", "CPU")

    def __init__(self) -> None:
        self._computer = None
        self._cpu_type = None
        self._temp_type = None
        self.source = ""
        if not IS_WIN:
            return
        dll = self._find_dll()
        if not dll:
            return
        folder = os.path.dirname(dll)
        if folder not in sys.path:
            # Must happen before the first `import clr`: pythonnet resolves
            # dependent assemblies (HidSharp, System.Memory, ...) from sys.path.
            sys.path.insert(0, folder)
        try:
            import clr  # type: ignore  # pythonnet
        except Exception:
            return
        try:
            clr.AddReference("LibreHardwareMonitorLib")
            from LibreHardwareMonitor.Hardware import Computer, HardwareType, SensorType  # type: ignore
            comp = Computer()
            comp.IsCpuEnabled = True
            comp.Open()
            self._computer = comp
            self._cpu_type = HardwareType.Cpu
            self._temp_type = SensorType.Temperature
            self.source = "LibreHardwareMonitor"
        except Exception as e:
            log(T("CPU 温度读取不可用: %s", "CPU temperature reader unavailable: %s") % e)
            self._computer = None

    @staticmethod
    def _find_dll() -> str:
        dirs: list[str] = []
        meipass = getattr(sys, "_MEIPASS", "")
        if meipass:
            dirs += [os.path.join(meipass, "lhm"), meipass]
        here = os.path.dirname(os.path.abspath(__file__))
        dirs += [os.path.join(here, "lhm"), here]
        for d in dirs:
            p = os.path.join(d, "LibreHardwareMonitorLib.dll")
            if os.path.isfile(p):
                return p
        return ""

    def read(self) -> float | None:
        if self._computer is None:
            return None
        try:
            preferred: list[float] = []
            others: list[float] = []
            for hw in self._computer.Hardware:
                if hw.HardwareType != self._cpu_type:
                    continue
                hw.Update()
                for s in hw.Sensors:
                    if s.SensorType != self._temp_type:
                        continue
                    v = s.Value
                    if v is None:
                        continue
                    v = float(v)
                    if not math.isfinite(v) or v <= 0.0 or v > 150.0:
                        continue
                    name = s.Name or ""
                    if any(k in name for k in self.PREFER):
                        preferred.append(v)
                    else:
                        others.append(v)
            vals = preferred or others
            return max(vals) if vals else None
        except Exception:
            return None


# --------------------------------------------------------------------------- telemetry


class Telemetry:
    def __init__(self) -> None:
        self.gpu = NvidiaSmi()
        self.cpu_temp_reader = CpuTempReader()
        if self.cpu_temp_reader.source:
            log(T("CPU 温度源: %s", "CPU temperature source: %s") % self.cpu_temp_reader.source)
        self._net_last = None
        self._net_ts = 0.0
        self._cores_prev = None
        self.demo = False
        self._demo_t = 0.0
        self._fg_name = ""

    def _foreground(self) -> str:
        if not IS_WIN:
            return ""
        try:
            user32 = ctypes.windll.user32
            hwnd = user32.GetForegroundWindow()
            if not hwnd:
                return ""
            length = user32.GetWindowTextLengthW(hwnd)
            if length <= 0:
                return ""
            buf = ctypes.create_unicode_buffer(length + 1)
            user32.GetWindowTextW(hwnd, buf, length + 1)
            title = buf.value.strip()
            # App name is the process behind the window.
            pid = ctypes.c_ulong(0)
            user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
            if pid.value and psutil is not None:
                try:
                    name = psutil.Process(pid.value).name()
                    return (name + " · " + title) if title else name
                except Exception:
                    pass
            return title[:80]
        except Exception:
            return ""

    def _cpu_fallback(self) -> float:
        # Windows GetSystemTimes when psutil is not installed.
        if not IS_WIN:
            return 0.0
        try:
            class FILETIME(ctypes.Structure):
                _fields_ = [("lo", ctypes.c_uint32), ("hi", ctypes.c_uint32)]
            def ft(v: FILETIME) -> int:
                return (v.hi << 32) | v.lo
            idle, kernel, user = FILETIME(), FILETIME(), FILETIME()
            if not ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel), ctypes.byref(user)):
                return 0.0
            now = (ft(idle), ft(kernel), ft(user))
            prev = getattr(self, "_ft_prev", None)
            self._ft_prev = now
            if not prev:
                return 0.0
            didle = now[0] - prev[0]
            dk = now[1] - prev[1] + now[2] - prev[2]
            return max(0.0, min(100.0, 100.0 * (1.0 - didle / dk))) if dk > 0 else 0.0
        except Exception:
            return 0.0

    def _mem_fallback(self) -> dict[str, Any]:
        if not IS_WIN:
            return {"pct": 0.0, "used": 0, "total": 0}
        try:
            class MEMORYSTATUSEX(ctypes.Structure):
                _fields_ = [("dwLength", ctypes.c_ulong), ("dwMemoryLoad", ctypes.c_ulong),
                            ("ullTotalPhys", ctypes.c_ulonglong), ("ullAvailPhys", ctypes.c_ulonglong),
                            ("ullTotalPageFile", ctypes.c_ulonglong), ("ullAvailPageFile", ctypes.c_ulonglong),
                            ("ullTotalVirtual", ctypes.c_ulonglong), ("ullAvailVirtual", ctypes.c_ulonglong),
                            ("ullAvailExtendedVirtual", ctypes.c_ulonglong)]
            m = MEMORYSTATUSEX()
            m.dwLength = ctypes.sizeof(MEMORYSTATUSEX)
            ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m))
            total = int(m.ullTotalPhys)
            used = int(total - m.ullAvailPhys)
            return {"pct": rnd(100.0 * used / total) if total else 0.0,
                    "used": used, "total": total}
        except Exception:
            return {"pct": 0.0, "used": 0, "total": 0}

    def sample(self) -> dict[str, Any]:
        if self.demo:
            return self._sample_demo()
        now = time.time()
        cpu: dict[str, Any] = {"pct": 0.0, "cores": [], "temp": None, "freq": None, "name": ""}
        mem: dict[str, Any] = {"pct": 0.0, "used": 0, "total": 0}
        net = {"down": 0, "up": 0}
        if psutil is not None:
            try:
                cores = psutil.cpu_percent(interval=None, percpu=True) or []
                cores = [rnd(c) for c in cores]
                cpu["cores"] = cores
                cpu["pct"] = rnd(sum(cores) / len(cores)) if cores else rnd(psutil.cpu_percent(interval=None))
                freq = None
                try:
                    f = psutil.cpu_freq()
                    freq = rnd(f.current / 1000.0, 2) if f and f.current else None
                except Exception:
                    pass
                cpu["freq"] = freq
                try:
                    temps = psutil.sensors_temperatures() if hasattr(psutil, "sensors_temperatures") else {}
                    for key in ("coretemp", "k10temp", "cpu_thermal", "zenpower"):
                        arr = temps.get(key) if temps else None
                        if arr:
                            cpu["temp"] = rnd(max(t.current for t in arr))
                            break
                except Exception:
                    pass
            except Exception:
                pass
            try:
                vm = psutil.virtual_memory()
                mem = {"pct": rnd(vm.percent), "used": int(vm.used), "total": int(vm.total)}
            except Exception:
                mem = self._mem_fallback()
            try:
                nio = psutil.net_io_counters()
                t = time.monotonic()
                if self._net_last and t > self._net_ts:
                    dt = t - self._net_ts
                    net = {"down": max(0, int((nio.bytes_recv - self._net_last[0]) / dt)),
                           "up": max(0, int((nio.bytes_sent - self._net_last[1]) / dt))}
                self._net_last = (nio.bytes_recv, nio.bytes_sent)
                self._net_ts = t
            except Exception:
                pass
            try:
                cpu["name"] = (platform.processor() or platform.machine() or "")[:40]
            except Exception:
                pass
        else:
            cpu["pct"] = rnd(self._cpu_fallback())
            mem = self._mem_fallback()
        if cpu.get("temp") is None:
            t = self.cpu_temp_reader.read()
            if t is not None:
                cpu["temp"] = rnd(t)
        gpu = self.gpu.sample()
        try:
            uptime = int(time.time() - psutil.boot_time()) if psutil is not None else 0
        except Exception:
            uptime = 0
        sysinfo = {
            "host": socket.gethostname(),
            "os": ("Windows " + platform.release()) if IS_WIN else platform.platform()[:28],
            "uptime": uptime,
            "fg": self._foreground(),
        }
        return {
            "t": "state", "ts": round(now, 3),
            "cpu": cpu, "mem": mem, "gpu": gpu, "net": net, "sys": sysinfo,
        }

    # ---- demo mode -----------------------------------------------------------------

    def _sample_demo(self) -> dict[str, Any]:
        self._demo_t += 1.0
        t = self._demo_t
        pct = 27.0 + 14.0 * math.sin(t / 5.0) + 6.0 * math.sin(t / 1.7)
        cores = [max(2.0, min(99.0, pct + 18.0 * math.sin(t / 3.0 + i * 0.7) + random.uniform(-4, 4)))
                 for i in range(8)]
        gpu_pct = max(3.0, min(99.0, 41.0 + 23.0 * math.sin(t / 6.0 + 1.0) + random.uniform(-3, 3)))
        mem_pct = 46.0 + 3.0 * math.sin(t / 9.0)
        total_mem = 32 * 1024 ** 3
        total_vram = 8 * 1024 ** 3
        down = int(1_250_000 + 900_000 * math.sin(t / 4.0) + random.uniform(0, 120_000))
        up = int(68_000 + 40_000 * math.sin(t / 3.0 + 2.0) + random.uniform(0, 20_000))
        return {
            "t": "state", "ts": round(time.time(), 3),
            "cpu": {"pct": rnd(pct), "cores": [rnd(c) for c in cores], "temp": rnd(58 + 4 * math.sin(t / 8)),
                    "freq": rnd(3.6 + 0.4 * math.sin(t / 7), 2), "name": "AMD Ryzen 7 5800X 8-Core"},
            "mem": {"pct": rnd(mem_pct), "used": int(total_mem * mem_pct / 100), "total": total_mem},
            "gpu": {"name": "NVIDIA GeForce RTX 3060 Ti", "pct": rnd(gpu_pct),
                    "temp": rnd(52 + 5 * math.sin(t / 9)), "used": int(total_vram * 0.38),
                    "total": total_vram, "mem_pct": rnd(38.0)},
            "net": {"down": max(0, down), "up": max(0, up)},
            "sys": {"host": "DESKTOP-7K2M9Q", "os": "Windows 11", "uptime": 11370 + int(t),
                    "fg": "chrome.exe · 哔哩哔哩 (゜-゜)つロ 干杯~"},
        }


# --------------------------------------------------------------------------- notifications


class NotificationHub:
    """Collects new toast notifications from Windows (QQ / Discord) and exposes a
    small queue for the broadcaster. Optional local HTTP intake is provided by
    `push()` so other tools can inject messages too."""

    def __init__(self, demo: bool = False, all_apps: bool = False) -> None:
        self.demo = demo
        self.all_apps = all_apps
        self.queue: "queue.Queue[dict[str, Any]]" = queue.Queue()
        self.enabled = False
        self.status = "off"
        self._stop = threading.Event()
        self._thread: threading.Thread | None = None
        self._id = 0
        self._lock = threading.Lock()
        self._demo_t = 0
        self._demo_next = 0.0

    def start(self) -> None:
        if self.demo:
            self.enabled = True
            self.status = "demo"
            self._thread = threading.Thread(target=self._demo_loop, daemon=True)
            self._thread.start()
            return
        if not IS_WIN:
            self.status = "unsupported"
            return
        self._thread = threading.Thread(target=self._win_loop, daemon=True)
        self._thread.start()

    def stop(self) -> None:
        self._stop.set()

    def push(self, app: str, title: str, body: str = "") -> None:
        with self._lock:
            self._id += 1
            nid = self._id
        self.queue.put({
            "t": "notify", "id": nid, "app": app,
            "title": title[:80], "body": body[:240], "ts": round(time.time(), 3),
        })

    # ---- demo ----------------------------------------------------------------------

    def _demo_loop(self) -> None:
        script = [
            ("discord", "Rust 开黑群", "Alex：今晚 10 点 Rust wipe，上号吗？"),
            ("qq", "开黑小队(4)", "阿杰：今晚 9 点来不来？就差你一个了"),
            ("discord", "Dev 频道", "Mina：PR #531 我看过了，LGTM 👍"),
            ("qq", "李工", "那个镜像包我传到 NAS 了，地址发你"),
        ]
        i = 0
        self._demo_next = time.monotonic() + 2.5
        while not self._stop.is_set():
            now = time.monotonic()
            if now >= self._demo_next:
                app, title, body = script[i % len(script)]
                i += 1
                self.push(app, title, body)
                self._demo_next = now + random.uniform(7.0, 13.0)
            self._stop.wait(0.2)

    # ---- Windows WinRT notification listener ---------------------------------------

    def _win_loop(self) -> None:
        try:
            asyncio.run(self._win_async())
        except Exception as exc:
            self.status = "error: %s" % exc
            log(T("通知监听不可用：%s（可改用 --demo 或仅使用性能面板）",
                  "Notification listener unavailable: %s (use --demo or the telemetry panel only)") % exc)

    async def _win_async(self) -> None:
        try:
            from winrt.windows.ui.notifications.management import (
                UserNotificationListener, UserNotificationListenerAccessStatus)
            from winrt.windows.ui.notifications import NotificationKinds
        except Exception:
            try:
                from winsdk.windows.ui.notifications.management import (
                    UserNotificationListener, UserNotificationListenerAccessStatus)
                from winsdk.windows.ui.notifications import NotificationKinds
            except Exception as exc:
                self.status = "winrt missing"
                log(T("未安装 Windows 通知组件（pywinrt）：%s", "Windows notification components (pywinrt) are missing: %s") % exc)
                return
        listener = UserNotificationListener.current
        try:
            access = listener.get_access_status()
        except Exception:
            access = None
        if access != UserNotificationListenerAccessStatus.ALLOWED:
            try:
                access = await listener.request_access_async()
            except Exception:
                pass
        if access != UserNotificationListenerAccessStatus.ALLOWED:
            self.status = "denied"
            log(T("Windows 通知访问未授权：设置 → 系统 → 通知 → 允许应用访问通知，然后重启本程序",
                  "Windows notification access denied: Settings > System > Notifications > allow apps to access notifications, then restart this app"))
            return
        self.status = "listening"
        self.enabled = True
        log(T("Windows 通知监听已就绪（QQ / Discord 消息会同步到掌机）",
              "Windows notification listener ready (QQ / Discord messages are mirrored to the handheld)"))
        seen: set[int] = set()
        first = True
        while not self._stop.is_set():
            try:
                notes = await listener.get_notifications_async(NotificationKinds.TOAST)
                for n in notes:
                    nid = int(n.id)
                    if nid in seen:
                        continue
                    seen.add(nid)
                    if first:
                        continue
                    info = n.app_info
                    name = ""
                    aumid = ""
                    try:
                        name = info.display_info.display_name or ""
                        aumid = info.app_user_model_id or ""
                    except Exception:
                        pass
                    app = self._classify(name, aumid)
                    if not app and not self.all_apps:
                        continue
                    title, body = "", ""
                    try:
                        binding = n.notification.visual.get_binding("ToastGeneric")
                        if binding:
                            texts = [t.text for t in binding.get_text_elements() if t.text]
                            if texts:
                                title = texts[0]
                                body = " ".join(texts[1:])
                    except Exception:
                        pass
                    if not title and not body:
                        title = name or "新消息"
                    self.push(app or "other", title, body)
                first = False
                if len(seen) > 2048:
                    seen = set(list(seen)[-512:])
            except Exception:
                pass
            await asyncio.sleep(0.5)

    @staticmethod
    def _classify(name: str, aumid: str) -> str:
        s = (name + " " + aumid).lower()
        if any(k in s for k in ("qq", "tencent.qq", "腾讯qq")):
            return "qq"
        if any(k in s for k in ("discord",)):
            return "discord"
        return ""

    def drain(self) -> list[dict[str, Any]]:
        out: list[dict[str, Any]] = []
        while True:
            try:
                out.append(self.queue.get_nowait())
            except queue.Empty:
                break
        return out



# --------------------------------------------------------------------------- network


def local_ip_for(peer: str | None = None) -> str:
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect((peer or "8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        if ip and not ip.startswith("127."):
            return ip
    except Exception:
        pass
    try:
        return socket.gethostbyname(socket.gethostname())
    except Exception:
        return "127.0.0.1"


def broadcast_targets() -> list[str]:
    out = {"255.255.255.255"}
    if psutil is not None:
        try:
            for addrs in psutil.net_if_addrs().values():
                for a in addrs:
                    if a.family == socket.AF_INET and a.netmask and a.address:
                        try:
                            net = ipaddress.IPv4Network(a.address + "/" + a.netmask, strict=False)
                            if net.prefixlen < 31 and not a.address.startswith("127."):
                                out.add(str(net.broadcast_address))
                        except Exception:
                            pass
        except Exception:
            pass
    return sorted(out)


class Agent:
    def __init__(self, args: argparse.Namespace) -> None:
        self.args = args
        self.telemetry = Telemetry()
        self.telemetry.demo = args.demo
        self.hub = NotificationHub(demo=args.demo, all_apps=args.all)
        self.token = (args.token or "").strip()
        self.name = socket.gethostname()
        self.stop = threading.Event()
        self.clients: list[socket.socket] = []
        self.clients_lock = threading.Lock()
        self.unread = {"qq": 0, "discord": 0}
        self.last_notify: list[dict[str, Any]] = []
        self.started = time.time()
        self.state: dict[str, Any] = {}
        self.tcp_port = args.port
        self.disco_port = args.disco_port

    # ---- broadcast ----

    def broadcaster(self) -> None:
        next_state = 0.0
        while not self.stop.is_set():
            now = time.monotonic()
            if now >= next_state:
                next_state = now + self.args.interval
                self.state = self.telemetry.sample()
                self.state["apps"] = dict(self.unread)
                self.state["notifies"] = self.last_notify[-8:]
                self.send_all(self.state)
            for n in self.hub.drain():
                app = n.get("app")
                if app in self.unread:
                    self.unread[app] += 1
                self.last_notify.append({"id": n["id"], "app": app,
                                         "title": n["title"], "body": n["body"],
                                         "ts": n["ts"]})
                self.last_notify = self.last_notify[-8:]
                self.send_all(n)
                log(T("通知 %s: %s — %s", "Notify %s: %s — %s") % (n.get("app"), n.get("title"), n.get("body")))
            self.stop.wait(0.1)

    def send_all(self, obj: dict[str, Any]) -> None:
        line = (json.dumps(obj, ensure_ascii=False) + "\n").encode("utf-8")
        with self.clients_lock:
            clients = list(self.clients)
        dead = []
        for c in clients:
            try:
                c.sendall(line)
            except Exception:
                dead.append(c)
        if dead:
            with self.clients_lock:
                for c in dead:
                    if c in self.clients:
                        self.clients.remove(c)
                    try:
                        c.close()
                    except Exception:
                        pass

    # ---- discovery ----

    def discovery(self) -> None:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        except Exception:
            pass
        try:
            sock.bind(("", self.disco_port))
        except Exception as exc:
            log(T("UDP 发现端口 %d 绑定失败：%s", "Failed to bind UDP discovery port %d: %s") % (self.disco_port, exc))
            return
        sock.settimeout(0.5)
        last = 0.0
        while not self.stop.is_set():
            now = time.monotonic()
            if now - last >= 2.0:
                last = now
                beacon = {
                    "app": APP, "proto": PROTO, "name": self.name, "role": "pc-exe",
                    "ip": local_ip_for(), "port": self.tcp_port,
                    "disco": self.disco_port, "token": bool(self.token),
                    "ver": VERSION,
                }
                raw = json.dumps(beacon).encode("utf-8")
                for b in broadcast_targets():
                    try:
                        sock.sendto(raw, (b, self.disco_port))
                    except Exception:
                        pass
            try:
                data, addr = sock.recvfrom(4096)
            except socket.timeout:
                continue
            except Exception:
                continue
            try:
                msg = json.loads(data.decode("utf-8", "replace"))
            except Exception:
                continue
            if msg.get("q") == APP + ".who":
                beacon = {
                    "app": APP, "proto": PROTO, "name": self.name, "role": "pc-exe",
                    "ip": local_ip_for(addr[0]), "port": self.tcp_port,
                    "disco": self.disco_port, "token": bool(self.token),
                    "ver": VERSION,
                }
                try:
                    sock.sendto(json.dumps(beacon).encode("utf-8"), addr)
                except Exception:
                    pass
        try:
            sock.close()
        except Exception:
            pass

    # ---- TCP ----

    def serve(self) -> None:
        srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        srv.bind(("0.0.0.0", self.tcp_port))
        srv.listen(4)
        srv.settimeout(1.0)
        log(T("TCP %d 等待掌机连接", "TCP %d waiting for the handheld") % self.tcp_port)
        while not self.stop.is_set():
            try:
                c, addr = srv.accept()
            except socket.timeout:
                continue
            except Exception:
                break
            threading.Thread(target=self.client, args=(c, addr), daemon=True).start()
        try:
            srv.close()
        except Exception:
            pass

    def client(self, c: socket.socket, addr: tuple[str, int]) -> None:
        c.settimeout(5.0)
        try:
            f = c.makefile("rb")
            raw = f.readline(MAX_LINE)
            hello = json.loads(raw.decode("utf-8", "replace")) if raw else {}
            if hello.get("t") != "hello":
                c.close()
                return
            if self.token and str(hello.get("token") or "") != self.token:
                c.sendall((json.dumps({"t": "denied", "why": "token"}, ensure_ascii=False) + "\n").encode())
                c.close()
                log(T("拒绝 %s：配对码不对", "Rejected %s: wrong pairing code") % addr[0])
                return
            c.sendall((json.dumps({"t": "welcome", "proto": PROTO, "name": self.name,
                                   "ver": VERSION}, ensure_ascii=False) + "\n").encode())
            c.settimeout(None)
            with self.clients_lock:
                self.clients.append(c)
            log(T("掌机已连接：%s（%s）", "Handheld connected: %s (%s)") % (addr[0], hello.get("device") or "unknown"))
            if self.state:
                c.sendall((json.dumps(self.state, ensure_ascii=False) + "\n").encode())
            # Read handheld messages on this thread (hello reader is buffered,
            # so use the same file object for subsequent lines).
            while not self.stop.is_set():
                line = f.readline(MAX_LINE)
                if not line:
                    break
                try:
                    msg = json.loads(line.decode("utf-8", "replace"))
                except Exception:
                    continue
                t = msg.get("t")
                if t == "ping":
                    c.sendall((json.dumps({"t": "pong", "ts": msg.get("ts")}) + "\n").encode())
                elif t == "cmd":
                    op = msg.get("op")
                    if op == "clear_notify":
                        if msg.get("app") in self.unread:
                            self.unread[msg["app"]] = 0
                        else:
                            self.unread = {"qq": 0, "discord": 0}
                        self.last_notify = []
                        self.state["notifies"] = []
                        self.state["apps"] = dict(self.unread)
                    elif op == "demo_notify":
                        self.hub.push(msg.get("app") or "qq", msg.get("title") or "测试消息",
                                      msg.get("body") or "这是一条来自电脑的测试通知")
                    elif op == "push_notify":
                        app_id = str(msg.get("app") or "other")
                        if app_id not in ("qq", "discord"):
                            app_id = "other"
                        self.hub.push(app_id, str(msg.get("title") or "网页消息")[:80],
                                      str(msg.get("body") or "")[:240])
        except Exception:
            pass
        finally:
            with self.clients_lock:
                if c in self.clients:
                    self.clients.remove(c)
            try:
                c.close()
            except Exception:
                pass
            log(T("掌机断开：%s", "Handheld disconnected: %s") % addr[0])

    def run(self) -> None:
        self.telemetry.sample()  # prime CPU / network counters
        self.hub.start()
        threading.Thread(target=self.discovery, daemon=True).start()
        threading.Thread(target=self.broadcaster, daemon=True).start()
        threading.Thread(target=self.serve, daemon=True).start()
        ip = local_ip_for()
        print("")
        print("  BananaDeck PC agent %s" % VERSION)
        print("  PC      : %s (%s %s)" % (self.name, platform.system(), platform.release()))
        print("  Address : %s  TCP %d  /  UDP discovery %d" % (ip, self.tcp_port, self.disco_port))
        print("  Mode    : %s" % (T("演示", "demo") if self.args.demo else T("实时", "live")))
        print("  Notify  : %s" % (T("演示消息", "demo messages") if self.args.demo else
                                 T("Windows 通知 (QQ / Discord)", "Windows toast (QQ / Discord)")))
        if self.token:
            print("  %s: %s" % (T("配对码  ", "Pair    "), self.token))
        print("  Stop    : Ctrl+C")
        print("")
        try:
            while True:
                time.sleep(0.5)
        except KeyboardInterrupt:
            print("\nbye")
        finally:
            self.stop.set()
            self.hub.stop()


def main() -> None:
    ap = argparse.ArgumentParser(description=T("BananaDeck 电脑端代理", "BananaDeck PC agent"))
    ap.add_argument("--demo", action="store_true", help=T("使用模拟数据与模拟 QQ/Discord 消息", "fake telemetry and fake QQ/Discord messages"))
    ap.add_argument("--port", type=int, default=DEFAULT_TCP_PORT)
    ap.add_argument("--disco-port", type=int, default=DEFAULT_DISCO_PORT)
    ap.add_argument("--interval", type=float, default=1.0, help=T("状态包间隔秒数", "seconds between state packets"))
    ap.add_argument("--token", default="", help=T("可选配对码，掌机需填写相同内容", "optional pairing code the handheld must enter"))
    ap.add_argument("--all", action="store_true", help=T("镜像所有应用的通知（默认仅 QQ / Discord）", "mirror notifications from every app, not only QQ / Discord"))
    ap.add_argument("--once", action="store_true", help=T("输出一次遥测 JSON 后退出", "print one telemetry sample as JSON and exit"))
    ap.add_argument("--version", action="version", version="%(prog)s " + VERSION)
    args = ap.parse_args()
    if args.once:
        t = Telemetry()
        t.demo = args.demo
        json.dump(t.sample(), sys.stdout, ensure_ascii=False, indent=2)
        print()
        return
    if hasattr(sys.stdout, "reconfigure"):
        try:
            sys.stdout.reconfigure(encoding="utf-8")
        except Exception:
            pass
    Agent(args).run()


if __name__ == "__main__":
    main()
