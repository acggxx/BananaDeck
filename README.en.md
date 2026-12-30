# BananaDeck

[中文](README.md) | **English**

**Dual-screen PC companion for BananaOS** — turns your RG DS Plus / RG DS handheld into a second screen for your PC: the top screen shows a big pixel clock plus mirrored QQ / Discord notifications, while the bottom screen shows live PC stats (CPU, memory, GPU, network, system). Both sides talk directly over the same Wi-Fi LAN — no router port forwarding, no account login, and the clock keeps working offline.

## What's New in v1.0.3 — Three-source compatibility (PC exe > CFM > BFM)

- **Web status cards follow active source**: when connected to PC exe, the "🖥 BananaDeck" web panel displays live PC CPU/GPU/memory/network telemetry (plus a small handheld reference line); without exe it clearly labels values as handheld local telemetry.
- **Auto multi-source**: PC agent (exe) has top priority. When no exe is online, the handheld automatically connects to local CFM embedded service (multiplexed on CFM's HTTP port 8081) or BFM embedded service (port 8080).
- **Hot switch to exe**: while on a local fallback, UDP 47820 beacons are monitored and the handheld switches back to PC exe within ~2 seconds of the PC agent coming online; when exe exits it falls back cleanly to CFM without stale-beacon flapping.
- **Embedded local telemetry & shared notifications**: CFM/BFM supply live handheld CPU usage/clock/temperature, GPU temperature, memory, network rates and uptime, plus a cross-process notification bus so messages pushed from either web page reach connected clients.
- **Web BananaDeck panel in CFM & BFM**: "🖥 BananaDeck" button in the top bar opens a bilingual panel to view active source/priority, push notifications to the handheld top screen (auto-forwarded to PC exe via `push_notify` when exe is active), switch themes live (`theme.txt` hot reload ~1s), and copy the PC exe download link.
- **PC agent**: adds `push_notify` cmd handling and `"role": "pc-exe"` in UDP discovery beacons.

## What's New in v1.0.2

- **Bottom-screen black-screen fix at launch**: opening BananaDeck from Ports no longer leaves the lower screen dark for about half a minute. The Ports launcher parks the bottom panel first and writes two lines to `/run/banana/panel-off` (the backlight path and `DSI-1`); `launch.sh` now reads only the first line's path, turns the bottom backlight on immediately at startup and removes the file, instead of waiting for the system daemon to notice the first bottom-screen frame. Everything else is unchanged from 1.0.1

## What's New in v1.0.1

- **Theme picker**: press `SELECT` or the footer theme button to open a secondary menu and choose by **theme name + preview image** (see below). `←/→` move within a row, `↑/↓` move a row and turn pages, `A` applies, `B` cancels, or just tap a card. The active card has a bold outline and a ▶ marker; the choice is saved to `theme.txt` and restored on restart
- **Importable custom themes & configurable layouts**: drop a theme pack into `/data/BananaDeck/themes/` to customize 22 color tokens, radius / border / shadow, gradient or wallpaper backgrounds, fonts, and the layout of top-screen clock/messages and bottom widgets. Ships with `tools/validate_theme.py` and a GitHub Actions check; a template and 4 sample themes (Cyber Green / Asuka / EVA Duo / Minimal) are included
- **QQ / Discord notification mirroring**: the PC agent reads Windows system notifications and pushes them to the handheld in real time, with app-colored badges, title, body and relative time; new messages flash and the unread summary reads `QQ n · Discord k` (**WeChat notifications are no longer mirrored**)
- **Bilingual UI**: follows the system language automatically (the handheld reads the BananaOS config, the PC agent reads the Windows display language), or force one with `BANANADECK_LANG=zh|en`

Built-in themes use a **flat pixel-grid style**: 40px side margins, a 944px content width in a 12-column grid (64 + 16 gutter), 2px outlines, 2px hard shadows (0 / 2), square corners (0 radius), cards / buttons / tabs all aligned to the same straight grid, and role-based type (18–24px body / labels, 28–40px headings). The whole UI is **bilingual (Chinese / English)** and follows the system language automatically (the handheld reads `language` from BananaOS `/data/banana/settings.conf`, the PC agent reads the Windows display language; `BANANADECK_LANG=zh|en` overrides). Beyond the built-in themes it also supports **importable custom themes and configurable layouts**: drop a theme pack into `/data/BananaDeck/themes/` to change colors, corner radius / border / shadow, gradient or wallpaper backgrounds and fonts, and use `layout` to restyle the top clock/messages and bottom widgets (see [docs/CUSTOM_THEMES.md](docs/CUSTOM_THEMES.md)). It ships with three built-in themes — **Pink (default) / Blue / Black** — plus a bundled **Cyber Green** sample theme in `themes/`. Pink and Blue follow the handheld body colors, while Black is an **EVA Unit-01 palette** (deep purple-black background + purple outlines + neon-green accent + amber `#F4A81B` text). Switch anytime on the handheld: `SELECT` or the theme button at the bottom of the lower screen opens a **theme picker** with theme names and preview images; confirm with `A` (or tap a card) and the choice is remembered automatically, with Pixelify Sans + Fusion Pixel CJK font — it blends right in with the system menu.

![BananaDeck top and bottom screens](docs/screenshots/preview-en.png)

| Top screen · Clock + messages | Bottom screen · PC status | Connection page |
| --- | --- | --- |
| ![Top screen](docs/screenshots/top-en.png) | ![Bottom screen](docs/screenshots/bottom-en.png) | ![Connection page](docs/screenshots/connect-en.png) |

**Three themes**

| Pink (default · Coral Pink: light pink background, from the Coral Pink body) | Blue (Metallic Blue, from the Metallic Blue body) | Black (EVA Unit-01 palette: deep purple-black + purple outlines + neon-green accent + amber `#F4A81B` text) |
| --- | --- | --- |
| ![Pink theme](docs/screenshots/theme-pink-en.png) | ![Blue theme](docs/screenshots/theme-blue-en.png) | ![Black theme](docs/screenshots/theme-black-en.png) |

**Theme picker** (theme name + preview image, opened with `SELECT`)

![Theme picker](docs/screenshots/theme-picker-en.png)

---

## Features

**Top screen (1024×768)**

- Big pixel clock `HH:MM` and `Month Day, Weekday` — completely local, so it keeps running even when the PC is disconnected
- QQ / Discord notification cards: app-colored square badge (QQ blue, Discord indigo), title, body up to 2 lines, relative time; when a new message arrives the card border flashes and the unread summary updates (`QQ n · Discord k`)
- Shows up to 3 of the latest messages; press `Y` to clear them all (and tell the PC agent to clear its queue too)
- Top-right has a single status tag: `Connected` / `Pairing code required` / `Searching for PC…` (the hostname moves to the host chip in Overview); next to it is the **handheld battery tag** (battery icon + percentage; charging / full shown in green with "Charging / Full" label; turns red at ≤15%)

**Bottom screen (1024×768)**

- **Overview page**: three ring-gauge cards for CPU / memory / GPU (CPU temperature & frequency, memory available & total, GPU temperature & VRAM usage), a network card (download / upload rates + 60-second dual-color sparkline), and a system card (foreground window, uptime, **handheld battery** read directly from `/sys/class/power_supply`)
- **Connection page**: when disconnected, a search radar + discovered-PC list + three-step setup guide; when connected, PC info (protocol / refresh / auto-discovery chips) and notes on "auto discovery / message mirroring". **Both states carry a Releases QR card** (`https://github.com/acggxx/BananaDeck/releases/`) — scan it with a phone to download the PC side
- Bottom "Overview / Connect" buttons are touch-enabled; the theme button and `SELECT` open a **theme picker** (theme name + preview image). Use the arrow keys or press `SELECT` again to preview, `A` to apply, `B` to cancel, or tap a card directly. The applied theme is saved to `/data/BananaDeck/theme.txt` and restored on restart
- Three built-in themes: **Pink** (default; Coral Pink: light coral background `#F3CEC9` + dark brown text + brick-red accent `#A5413D`), **Blue** (Metallic Blue: indigo background + royal blue `#6E86FF`), **Black** (**EVA Unit-01 palette**: deep purple-black `#07050D` + purple outlines `#7B3FD8` + neon-green accent `#B6FF3A` + amber text `#F4A81B` / dim `#DB9A1B`); QQ blue / Discord indigo app badges keep their brand colors
- **Custom themes & layouts**: import `/data/BananaDeck/themes/<id>/theme.json` (or a single `<id>.json` file) to override 22 color tokens, radius/border/shadow/accent bar, gradient or PNG/JPG/BMP wallpapers and fonts. Top screen supports `split` / `clock_center` presets with individual clock/status/messages visibility; bottom screen supports `default` / `no_gpu` presets or free-form `widgets` with `gauge` / `bar` styles. Example themes live under `themes/`; `tools/validate_theme.py` and GitHub Actions validate packs and `registry.json` (full guide: [docs/CUSTOM_THEMES.md](docs/CUSTOM_THEMES.md))
- **Bilingual UI**: the handheld reads `language` from `/data/banana/settings.conf` plus `LANG` env vars — Chinese locale shows Chinese, everything else shows English; `BANANADECK_LANG=zh|en` forces a choice

**PC side (Windows 10 / 11)**

- `BananaDeck-PC.exe` standalone agent (packaged from `bananadeck_pc.py` with PyInstaller): **no Python / pip / runtime needed** — just double-click `BananaDeck-PC.bat`; broadcasts a UDP beacon every 2 seconds, answers immediately when the handheld asks; once the handheld connects over TCP it pushes a state snapshot every second plus real-time QQ / Discord notifications
- CPU (total usage / per-core / frequency / temperature — on Windows temperature is read through the bundled LibreHardwareMonitorLib + PawnIO driver), memory, NVIDIA GPU (`nvidia-smi`: usage, temperature, VRAM), network rates (psutil), foreground window, system info
- **QQ / Discord notification mirroring**: reads Windows Toasts through `UserNotificationListener` (pywinrt) and classifies apps by display name / AUMID; `--all` mirrors notifications from all apps. For Discord, enable desktop notifications in its settings and keep Windows Focus Assist / Do Not Disturb from blocking them
- `--demo` demo mode: fake telemetry + random QQ / Discord messages every 7–13 seconds, so you can preview the UI without a PC or these apps running
- The PC console output and `--help` text are bilingual too and follow the system language (`BANANADECK_LANG=zh|en` overrides)
- The exe bundles the Python runtime and all dependencies; source mode (`bananadeck_pc.py` + `requirements.txt`) is for development and troubleshooting only

**Handheld side (RG DS Plus / RG DS)**

- Pure C++17 native app, statically linked (musl), cross-compiled with Zig, a single ~9.4 MB binary with no SDL / GTK / Python dependency
- Drives `DSI-2` (top screen) and `DSI-1` (bottom screen) directly through DRM/KMS dumb buffers; a 1024×1536 software RGBA canvas is composed once and then split per screen
- **RG DS auto-adaptation**: the same binary supports both the RG DS Plus (two 1024×768 panels) and the RG DS (two 640×480 4-inch IPS panels). At startup it reads the real resolution of both DSI panels from KMS; the logical layout is still drawn at 1024×768, and if a panel is not 1024×768 the frame is area-averaged down to the actual panel resolution (640×480 is exactly 5/8). Touch input is normalized from the raw coordinate range back to 1024×768 logical coordinates, and buttons, touch, theme switching and the PC protocol are identical — no separate build needed
- Draws TrueType text itself (stb_truetype, per-codepoint fallback between Latin and CJK fonts); square cards (2px outline + 2px hard shadow), ring gauges and pixel-style icons are all rendered procedurally; CJK wrapping applies basic kinsoku (no leading punctuation) and English wraps on word boundaries
- Built-in pure C++ QR encoder (byte mode, ECC level M, versions 1–6, picks the best of 8 masks) with no external dependencies; the connection page QR is generated on the fly
- Switch between all loaded themes at runtime via the theme picker (3 built-in + custom themes), with the background cache rebuilt immediately
- Flat background cache + scanline rasterization + image decode cache; measured ~12–30 ms/frame (~26 ms with the theme picker open)

---

## Handheld installation

Release packages (choose one; prebuilt downloads are also available on GitHub Releases: <https://github.com/acggxx/BananaDeck/releases/latest> — assets `BananaDeck-1.0.3-aarch64.zip`, `BananaDeck-1.0.3-root-drop.zip`, `BananaDeck-PC-1.0.3.zip`, `BananaDeck-1.0.3-all-in-one.zip`):

> **The same aarch64 package works for both RG DS Plus (1024×768) and RG DS (640×480)**: display resolution is detected and scaled automatically, so no separate builds are needed.

- `dist/BananaDeck-1.0.3-直接放根目录.zip`: **easiest**. Unzip its contents straight into the handheld's data partition root (the level where you can see `roms/`, usually `/data`). It already contains `BananaDeck/`, `roms/ports/BananaDeck.sh` and `roms/ports/images/BananaDeck.png`, so there is no need to run `install.sh`:

  ```sh
  scp BananaDeck-1.0.3-直接放根目录.zip root@<handheld-IP>:/data/
  ssh root@<handheld-IP>
  cd /data && unzip -o BananaDeck-1.0.3-直接放根目录.zip
  ```

- `dist/BananaDeck-1.0.3-aarch64.zip` / `dist/BananaDeck-1.0.3-直接放根目录.zip`: installer-script style. Unzip to any directory and run `sh install.sh`; the result is the same:

  ```sh
  scp BananaDeck-1.0.3-aarch64.zip root@<handheld-IP>:/tmp/
  ssh root@<handheld-IP>
  cd /tmp && unzip -o BananaDeck-1.0.3-aarch64.zip
  sh install.sh
  ```

  Both packages end up with:

  - `/data/BananaDeck/` (binary, fonts, PC agent scripts / standalone exe, screenshots; existing `token.txt` / `host.txt` / `theme.txt` are preserved)
  - `/data/roms/ports/BananaDeck.sh` (Ports entry)
  - `/data/roms/ports/images/BananaDeck.png`

2. Back on the handheld home screen: **Ports** → **BananaDeck**. If the Ports list has not refreshed on first launch, exit and re-enter the menu or reboot the handheld.

3. Run the PC agent (Windows): unzip `dist/BananaDeck-PC-1.0.3.zip` and double-click `BananaDeck-PC.bat`. **No Python, pip or extra runtime needed** — the exe bundles the runtime, psutil, Pillow and WinRT notification components and the LibreHardwareMonitorLib CPU temperature library (about 30 MB total, calls `BananaDeck-PC.exe` in the same folder). To preview first, double-click `BananaDeck-PC-demo.bat`, or check the "Connection" page on the handheld for guidance.

4. The handheld and the PC must be on the **same Wi-Fi / LAN**; when Windows Firewall pops up for the first time, allow **Private networks** for `BananaDeck-PC.exe` (UDP 47820 + TCP 47821).

> **Notification permission**: Windows 11 requires allowing `BananaDeck-PC.exe` under Settings → Privacy & security → Notifications (the agent pops up the authorization request on first run). This is required for QQ message mirroring; without it the status panel still works, but QQ messages won't be mirrored.
>
### Optional configuration

| File (on the handheld under `/data/BananaDeck/`) | Purpose |
| --- | --- |
| `token.txt` | Pairing code. If set, the PC agent must also be started with `--token <same code>`; otherwise the handheld shows "Pairing code required" and rejects the connection |
| `host.txt` | Fixed PC address, e.g. `192.168.5.19` or `192.168.5.19:47821`; if omitted, auto-discovery is used |
| `theme.txt` | Theme `id`: `pink` (default) / `blue` / `black` / `cyber-green`, or the `id` of a custom theme in `themes/`. Written automatically when you confirm in the theme picker, and can also be edited by hand |

The PC agent accepts the matching options: `--token CODE`, `--port 47821`, `--disco-port 47820`, `--interval 1`, `--all`.

---

## Buttons and touch

| Input | Action |
| --- | --- |
| `A` / `L1` / `R1` | Switch bottom-screen page (Overview ⇄ Connection) |
| `B` | On the Connection page: back to Overview; on Overview: exit the app |
| `Y` | Clear top-screen messages and tell the PC agent to clear its queue |
| `X` | Search for the PC again immediately (re-broadcast `who`) |
| `SELECT` | Open the theme picker; inside it, press again to preview the next theme, `←/→` to move within a row, `↑/↓` to move a row (auto page turn), `A` to apply, `B` to cancel |
| Volume keys `+` / `−` | Adjust both screens' brightness while BananaDeck runs (5% steps, hold to repeat, saved; system volume keys return on exit) |
| `START` / `MODE` | Exit the app |
| Touch the bottom "Overview / Connection" tab | Switch page |
| Touch the bottom "Theme · <active name>" button | Open the theme picker (same as `SELECT`); tap a card in the picker to apply it directly |

> Key codes follow BananaOS's `retrogame_joypad` mapping: physical A is `BTN_EAST (305)`, physical B is `BTN_SOUTH (304)`.
>
> The volume keys come from `gpio-keys-volume`: BananaDeck grabs that device exclusively while running, shows a brief brightness bar on the lower screen, and writes both `/sys/class/backlight/backlight{0,1}` and BananaOS's `/data/banana/backlight`. On exit (even a crash) the grab is released automatically and the volume keys control volume again.

---

## Directory layout

```text
BananaDeck/
├── README.md                 Chinese README
├── README.en.md              English README (this file)
├── docs/screenshots/         Screenshots (three theme previews + top/bottom/connection, rendered by the host renderer)
├── device/                   Handheld side (C++17, cross-compiled to an aarch64 static ELF; RG DS Plus / RG DS adaptive)
│   ├── src/
│   │   ├── main_device.cpp   Device entry: display, input, main loop, --probe / --dump, language detection
│   │   ├── main_host.cpp     Windows host renderer: generates top/bottom/preview/connect/settings screenshots (--lang zh|en)
│   │   ├── app.cpp/.h        UI: top clock + messages, bottom overview / connection page, background cache
│   │   ├── ui_kit.cpp/.h     Shared UI kit: Surface / Chip / Button / IconTile / Footer etc.
│   │   ├── theme.cpp/.h      Custom theme engine: JSON parser, built-in/custom registry, style & layout
│   │   ├── canvas.cpp/.h     Software RGBA canvas + stb_truetype text + stb_image wallpapers + shapes/rings/polylines + CJK/Latin wrapping
│   │   ├── qrcode.cpp/.h     Pure C++ QR encoder (byte mode / ECC M / auto mask)
│   │   ├── i18n.h            Chinese/English switching and system language detection
│   │   ├── drm.cpp/.h        DRM/KMS dual panel: dumb buffers, SETCRTC, PAGE_FLIP, scaling to actual panel resolution
│   │   ├── input.cpp/.h      evdev: gamepad / touch, restores tpctrl
│   │   ├── net.cpp/.h        UDP discovery + TCP long connection, JSON protocol
│   │   ├── json.h            Lightweight JSON parser
│   │   ├── model.h           Shared state model (Shared / State / Notify)
│   │   └── util.h            Colors / themes / time / number formatting
│   ├── third_party/          stb_truetype.h (v1.28, MIT), stb_image.h (v2.x, MIT / Public Domain)
│   ├── assets/fonts/         PixelifySans-Medium.ttf, fusion-pixel-12px-proportional-zh_hans.ttf
│   ├── images/BananaDeck.png App icon (256×256)
│   ├── launch.sh             Ports / Store launcher (handles /run/banana/panel-off)
│   └── ports/BananaDeck.sh   Ports entry
├── pc/
│   ├── BananaDeck-PC.exe     Windows standalone agent (no Python needed, build output)
│   ├── bananadeck_pc.py      Windows agent source (development / troubleshooting)
│   ├── requirements.txt      Source-mode dependencies: psutil + pywinrt (notifications) + Pillow
│   ├── BananaDeck-PC.bat     Double-click launcher (calls the standalone exe)
│   ├── BananaDeck-PC-demo.bat Double-click demo mode
│   ├── lhm/                  LibreHardwareMonitorLib.dll etc. (CPU temperature, MPL-2.0, includes NOTICE)
│   └── README-PC.txt         PC-side notes
├── themes/                   Community custom themes: _template/ and examples; registry.json is the index
├── docs/CUSTOM_THEMES.md     Custom theme development & submission guide
├── tools/validate_theme.py   Theme validation and registry.json build / freshness check
├── tools/package.py          Packaging script: builds the aarch64 installer zip, root-drop zip and PC zip
├── tools/build_pc_exe.py     Builds BananaDeck-PC.exe (PyInstaller, build machine only)
├── tools/qa/                 On-device QA tools: vpad.py (uinput virtual gamepad), device_qa.sh (port launch + key injection + frame grabs)
├── dist/                     Release packages
└── build/                    Build outputs (bananadeck-arm, bananadeck_host.exe, screenshots)
```

---

## Protocol (LAN, newline-delimited JSON)

**UDP 47820 · discovery**

- The PC agent sends a beacon to `255.255.255.255` and each interface's broadcast address every 2 seconds:
  `{"app":"bananadeck","proto":1,"name":"<hostname>","ip":"192.168.5.19","port":47821,"disco":47820,"token":false,"ver":"1.0.3"}`
- The handheld broadcasts `{"q":"bananadeck.who","proto":1}` every 2 seconds; the PC agent replies immediately with a unicast beacon. Beacons on the handheld expire after 15 seconds.

**TCP 47821 · data**

| Direction | Message |
| --- | --- |
| Handheld → PC | `{"t":"hello","proto":1,"device":"RG DS Plus","token":"..."}` |
| PC → handheld | `{"t":"welcome","proto":1,"name":"<hostname>","ver":"1.0.3"}` or `{"t":"denied","why":"token"}` |
| PC → handheld | Every `--interval` seconds (default 1 s): `{"t":"state","cpu":{...},"mem":{...},"gpu":{...},"net":{...},"sys":{...},"apps":{"qq":n,"discord":k},"notifies":[...]}` |
| PC → handheld | New message, immediately: `{"t":"notify","id":...,"app":"qq"|"discord","title":"...","body":"...","ts":...}` |
| Handheld → PC | `{"t":"ping","ts":...}` → `{"t":"pong","ts":...}` (every 5 seconds) |
| Handheld → PC | `{"t":"cmd","op":"clear_notify"}` / `{"t":"cmd","op":"demo_notify"}` |

`state.cpu`: `{pct, cores[], temp?, freq?, name?}`; `state.mem`: `{pct, used, total}` (bytes); `state.gpu`: `{name, pct, temp, used, total, mem_pct}` (`null` when there is no NVIDIA GPU); `state.net`: `{down, up}` (bytes/s); `state.sys`: `{host, os, uptime, fg}`.

---

## Building from source

Requires [Zig](https://ziglang.org/) (bundles clang and the musl cross toolchain; no separate GCC / cross compiler needed).

```sh
# Handheld (ARM64 static ELF)
zig c++ -std=c++17 -O2 -target aarch64-linux-musl -static \
  -I device/src -I device/third_party \
  device/src/main_device.cpp device/src/app.cpp device/src/ui_kit.cpp device/src/theme.cpp device/src/canvas.cpp \
  device/src/drm.cpp device/src/input.cpp device/src/net.cpp device/src/qrcode.cpp \
  -o build/bananadeck-arm

# Windows host renderer (generates screenshots; --lang en for the English set)
zig c++ -std=c++17 -O2 -I device/src -I device/third_party \
  device/src/main_host.cpp device/src/app.cpp device/src/ui_kit.cpp device/src/theme.cpp device/src/canvas.cpp device/src/qrcode.cpp \
  -o build/bananadeck_host.exe
./build/bananadeck_host.exe --fonts device/assets/fonts --out build/shots_fusion --lang en

# Standalone PC exe (build machine only: pip install pyinstaller pillow psutil + pc/requirements.txt)
python tools/build_pc_exe.py

# Package (the PC zip will include build/BananaDeck-PC.exe)
python tools/package.py
```

On-device debugging flags:

- `./bananadeck --probe --seconds 8`: does not initialize DRM / input (works over SSH), only verifies networking and render timing; prints `[probe] conn=1 pc=...` each frame
- `./bananadeck --dump /tmp/qa --dump-every 2`: while running, writes the top / bottom canvas to `top.bmp` / `bottom.bmp` every 2 seconds so you can check the actual dual-screen picture remotely

Launching remotely from a PC (no need to tap the Ports menu; the BananaOS menu releases DRM master):

```sh
printf '%s\n' /data/roms/ports/BananaDeck.sh > /run/banana/launch
```

---

## FAQ

- **Handheld stays on "Searching for PC…"**: make sure both are on the same LAN, the PC agent is running, and the firewall allows UDP 47820 / TCP 47821. You can hardcode the PC IP in `/data/BananaDeck/host.txt` (e.g. `192.168.5.19`) to skip broadcast discovery.
- **Shows "Pairing code required"**: the handheld's `/data/BananaDeck/token.txt` differs from the PC's `--token`, or the PC agent was started without `--token`.
- **GPU is empty**: only NVIDIA is supported (`nvidia-smi` in PATH); with integrated graphics / AMD cards the GPU card shows `--`, and everything else still works.
- **CPU temperature shows `--°C`**: psutil on Windows has no temperature API, so the PC agent reads CPU package sensors through the bundled LibreHardwareMonitorLib, which needs the PawnIO driver on the PC (run `winget install namazso.PawnIO` in an elevated terminal, then reopen the PC agent; on some machines the exe also needs to run as administrator). Without the driver only CPU temperature stays `--°C`; other metrics are unaffected. Linux hosts use psutil directly and need no driver.
- **No QQ / Discord messages**: both rely on Windows notification access — allow BananaDeck-PC.exe under Settings → System → Notifications, or rerun `BananaDeck-PC.bat` and accept the prompt; for Discord also enable desktop notifications in its settings and keep Windows Focus Assist / Do Not Disturb from blocking them. Then verify card rendering with `BananaDeck-PC.exe --demo`.
- **Wrong UI language**: it follows the system by default — the handheld reads `language` from `/data/banana/settings.conf` (`zh-*` → Chinese, anything else → English), the PC agent reads the Windows display language; set `BANANADECK_LANG=zh` or `en` to force one (export it before `launch.sh` on the handheld, or `set BANANADECK_LANG=en` on Windows).
- **Changing the theme**: press `SELECT` or touch the "Theme" button at the bottom of the lower screen to open the theme picker, then choose by theme name and preview image; you can also set `/data/BananaDeck/theme.txt` to a theme `id` and restart the app. Drop custom themes into `/data/BananaDeck/themes/<id>/` (or a single `<id>.json`); see [docs/CUSTOM_THEMES.md](docs/CUSTOM_THEMES.md).
- **Does the RG DS work?**: yes — install the same aarch64 package (`BananaDeck-1.0.3-aarch64.zip` or `BananaDeck-1.0.3-直接放根目录.zip`). The app reads the RG DS's 640×480 dual panels from DRM and scales the 1024×768 logical layout by 5/8; touch coordinates are normalized automatically and all other features match the RG DS Plus. The log will show `panel DSI-2 640x480` / `panel DSI-1 640x480` and `logical 1024x768 -> panel 640x480`.
- **Logs**: handheld `/data/BananaDeck/bananadeck.log`; PC agent prints directly to the terminal.

## Contributors

- [@acggxx](https://github.com/acggxx) — project author
- [@Majirefy](https://github.com/Majirefy) — shared UI kit and layout refactor (PR #1)
- [@zjz1012](https://github.com/zjz1012) — custom themes and configurable layout system (PR #2)

## License

- Project code: MIT
- `stb_truetype.h`: MIT (dual-licensed with public domain)
- `stb_image.h`: MIT / Public Domain dual license (used to decode community theme wallpapers)
- `PixelifySans-Medium.ttf`: SIL OFL 1.1
- `fusion-pixel-12px-proportional-zh_hans.ttf` (Fusion Pixel font): SIL OFL 1.1; license text in `device/assets/fonts/OFL-fusion-pixel.txt`
- LibreHardwareMonitorLib / HidSharp (v0.9.6) under `pc/lhm/`: Mozilla Public License 2.0; license text and notice in `pc/lhm/LICENSE-LibreHardwareMonitor.txt` and `pc/lhm/NOTICE.txt`
