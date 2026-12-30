# BananaDeck

**中文** | [English](README.en.md)

**BananaOS 双屏电脑副驾** —— 让 RG DS Plus / RG DS 掌机变成电脑的第二块屏幕：上屏是像素大时钟 + QQ / Discord 消息镜像，下屏是电脑实时状态面板（CPU、内存、GPU、网络、系统）。同一 Wi-Fi 局域网直连，无需路由器端口映射、无需登录账号，断网也能继续当时钟用。

## v1.0.3 新增：CFM / BFM / 电脑 exe 三方兼容（exe 优先）

- **网页状态卡片跟随数据源显示**：「🖥 BananaDeck」面板在连上电脑 exe 时直接显示电脑的 CPU/GPU/内存/网络实时数据（另附一行掌机参考温度/内存），未连 exe 时明确标注为掌机本机实时状态。
- **三种数据源自动兼容**：电脑端 exe 最高优先；未开 exe 时自动连接掌机本机的 **CFM 内嵌服务**（复用 8081 端口）或 **BFM 内嵌服务**（复用 8080 端口）；CFM 不可用时自动试 BFM。
- **exe 上线自动热切回**：处于 CFM/BFM 本机模式期间持续侦测 PC exe 的 UDP 47820 广播，一旦电脑 exe 上线，约 2 秒内主动断开本地连接并切回电脑 exe（完整电脑遥测 + Windows QQ / Discord 通知）；exe 退出后自动回落本机服务，并屏蔽旧广播残留防抖动。按 `X` 重搜也会立即从本机模式切去搜索 exe。
- **无需 exe 也有副屏内容与消息推送**：内嵌服务提供掌机本机实时 CPU 占用/频率/温度、GPU 温度、内存、网络速率与开机时长；CFM 与 BFM 通过共享消息总线互通通知（在任一网页推送，另一服务的内嵌客户端也能收到）。
- **CFM / BFM 网页新增「🖥 BananaDeck」面板**：顶栏一键打开，显示当前连接数据源与优先级规则、掌机本机实时指标；可直接向掌机上屏推送 QQ / Discord / 自定义样式消息或一键测试（若掌机已连电脑 exe，消息自动经 TCP `push_notify` 转发给电脑 exe 广播）；支持网页切换主题（写入 `theme.txt`，1.0.3 掌机程序约 1 秒热换肤无需重启）与一键复制 PC exe 下载地址。
- **PC exe 新命令**：`client()` 支持 `cmd` `op="push_notify"`（`app`/`title`/`body`），并把广播信标加上 `role: "pc-exe"` 标识。旧版 exe 与新版掌机仍可兼容连接（只是网页通知转发需要 1.0.3 版 exe）。
- **主题文件热加载**：掌机端每 1 秒检查一次 `theme.txt`，外部修改后自动换肤并刷新字体。

## v1.0.2 修复

- **下屏启动黑屏修复**：修复从 Ports 打开 BananaDeck 后，下屏要黑屏约半分钟才亮的问题。Ports 启动器会先关闭下屏背光，并在 `/run/banana/panel-off` 写入两行内容（背光路径 + `DSI-1`）；`launch.sh` 现在只取第一行路径，启动瞬间立即恢复下屏背光并清除该文件，不再等系统守护进程发现下屏有画面后才点亮。其余功能与 1.0.1 相同

## v1.0.1 新增功能

- **主题选择菜单**：`SELECT` 或底部主题按钮打开二级菜单，按**主题名 + 预览图**挑选（见下图）；`←/→` 同行切换、`↑/↓` 跨行翻页，`A` 确认、`B` 取消，也可直接触摸卡片。当前项有醒目描边与 ▶ 标记，选择自动保存到 `theme.txt`，重启保持
- **可导入自定义主题与可配置布局**：把主题包放进 `/data/BananaDeck/themes/`，即可自定义 22 个颜色、圆角/描边/阴影、渐变或壁纸背景、字体，以及上屏时钟/消息与下屏组件的布局；附带 `tools/validate_theme.py` 校验器与 GitHub Actions 自动检查。仓库内提供模板与 4 套示例主题（赛博绿 / 明日香 / 香丽 / 极简时钟）
- **QQ / Discord 消息镜像**：电脑端通过 Windows 系统通知读取并实时推送到掌机，上屏显示应用色标 + 标题 + 正文 + 相对时间，新消息闪烁提醒、未读汇总 `QQ n · Discord k`（**不再镜像微信消息**）
- **中英双语自适应**：随系统语言自动切换（掌机读 BananaOS 配置，电脑端读 Windows 显示语言），也可 `BANANADECK_LANG=zh|en` 强制指定

内置主题采用**直角像素网格风格**：40px 页边距、944px 内容宽、12 栏（64 + 16 栏沟）、2px 描边、2px 硬阴影（0 / 2 两档）、0 圆角，卡片 / 按钮 / 页签全部横平竖直对齐；字号按角色统一（18–24px 正文与标注，28–40px 标题），小屏上也能看清。界面支持**中文 / English 双语**，随系统默认语言自动切换（掌机读 BananaOS `/data/banana/settings.conf` 的 `language`，电脑端读 Windows 显示语言；也可用 `BANANADECK_LANG=zh|en` 强制指定）。除内置主题外，还支持**可导入自定义主题与可配置布局**：在掌机 `/data/BananaDeck/themes/` 放入主题包即可更换配色、圆角/描边/阴影、渐变或壁纸背景、自定义字体，并用 `layout` 调整上屏时钟/消息样式与下屏组件布局（详见 [docs/CUSTOM_THEMES.md](docs/CUSTOM_THEMES.md)）。内置 **粉色（默认）/ 蓝色 / 黑色** 三套主题，并随包附带 **赛博绿** 示例主题：粉色、蓝色取自机身配色，黑色为 **EVA 初号机配色**（深紫黑底 + 紫色描边 + 荧光绿强调 + 琥珀黄 `#F4A81B` 文字），可随时在掌机上切换：`SELECT` 键或触摸下屏底部主题按钮会打开**主题选择菜单**，按主题名与预览图挑选，确认后自动记忆（Pixelify Sans + 缝合像素中文字体），和系统菜单放在一起毫无违和感。

![BananaDeck 上下屏总览](docs/screenshots/preview.png)

| 上屏 · 时钟 + 消息 | 下屏 · 电脑状态 | 连接页 |
| --- | --- | --- |
| ![上屏](docs/screenshots/top.png) | ![下屏](docs/screenshots/bottom.png) | ![连接页](docs/screenshots/connect.png) |

**三种主题**

| 粉色（默认 · 珊瑚粉：浅粉背景，取自机身 Coral Pink） | 蓝色（金属蓝，取自机身 Metallic Blue） | 黑色（EVA 初号机配色：深紫黑底 + 紫色描边 + 荧光绿强调 + 琥珀黄 `#F4A81B` 文字） |
| --- | --- | --- |
| ![粉色主题](docs/screenshots/theme-pink.png) | ![蓝色主题](docs/screenshots/theme-blue.png) | ![黑色主题](docs/screenshots/theme-black.png) |

**主题选择菜单**（主题名 + 预览图，`SELECT` 打开，方向键选择）

![主题选择菜单](docs/screenshots/theme-picker.png)

---

## 功能

**上屏（1024×768）**

- 像素大时钟 `HH:MM`、`M月D日 星期X`，完全本地走时，和电脑断线也照常显示
- QQ / Discord 消息卡片：应用色方标（QQ 蓝、Discord 靛紫）、标题、正文最多两行、相对时间；新消息到达时卡片描边闪烁 + 未读汇总（`QQ n · Discord k`）
- 最多同时展示最近 3 条，`Y` 键一键清空（同时通知电脑端清空队列）
- 右上角只有一个状态标签：`已连接` / `需要配对码` / `正在寻找电脑…`（主机名移到概览页的 host chip）；旁边是**掌机电量标签**（电池图标 + 百分比，充电 / 充满显示绿色并标注「充电中 / 已充满」，≤15% 变红）

**下屏（1024×768）**

- **概览页**：CPU / 内存 / GPU 三张环形仪表卡（CPU 温度与频率、内存可用与总量、显卡温度与显存占用），网络卡（下载 / 上传速率 + 60 秒双色 sparkline），系统卡（前台窗口、开机时长、**掌机电量**，直接读取 `/sys/class/power_supply`）
- **连接页**：未连接时是搜索雷达 / 发现列表 + 三步接入指引；已连接时显示电脑信息（协议 / 刷新 / 自动发现 chips）与「自动发现 / 消息镜像」说明。**未连接与已连接两种状态都带 Releases 二维码卡片**（`https://github.com/acggxx/BananaDeck/releases/`），手机扫码即可下载电脑端
- 底部「概览 / 连接」按钮支持触摸切页；主题按钮与 `SELECT` 键会打开**主题选择菜单**（主题名 + 预览图，方向键或再次按 `SELECT` 预览，`A` 确认、`B` 取消，也可直接触摸卡片选择），确认后写入 `/data/BananaDeck/theme.txt`，重启保持
- 三套内置主题：**粉色**（默认，珊瑚粉：整屏浅珊瑚粉背景 `#F3CEC9` + 深棕文字 + 砖红强调色 `#A5413D`）、**蓝色**（金属蓝：靛蓝底 + 皇家蓝 `#6E86FF`）、**黑色**（**EVA 初号机配色**：深紫黑底 `#07050D` + 紫色描边 `#7B3FD8` + 荧光绿强调 `#B6FF3A` + 琥珀黄文字 `#F4A81B` / 次级 `#DB9A1B`）；QQ 蓝 / Discord 靛紫应用标识保留品牌色
- **自定义主题与布局**：支持 `/data/BananaDeck/themes/<id>/theme.json`（或单文件 `<id>.json`）导入，可覆盖 22 个颜色、圆角/描边/阴影/强调条、渐变或 PNG/JPG/BMP 壁纸、自定义字体；上屏 `split` / `clock_center` 预设并可分别开关时钟 / 状态 / 消息，下屏 `default` / `no_gpu` 预设或 `widgets` 自由坐标 + `gauge` / `bar` 样式。仓库 `themes/` 提供模板与示例主题，`tools/validate_theme.py` 与 GitHub Actions 校验主题包及 `registry.json` 索引（完整说明见 [docs/CUSTOM_THEMES.md](docs/CUSTOM_THEMES.md)）
- **中英文自适应**：掌机读取 `/data/banana/settings.conf` 的 `language` 与 `LANG` 环境变量，中文环境显示中文，其余显示英文；`BANANADECK_LANG=zh|en` 可强制覆盖

**电脑端（Windows 10 / 11）**

- `BananaDeck-PC.exe` 独立代理（由 `bananadeck_pc.py` 用 PyInstaller 打包）：**免安装 Python / pip / 任何运行库**，双击 `BananaDeck-PC.bat` 即用；每 2 秒 UDP 广播 beacon，掌机发来查询时立即应答；掌机 TCP 连上后每秒推送一份状态快照，QQ / Discord 通知实时推送
- CPU（总占用 / 各核 / 频率 / 温度；温度在 Windows 由内置 LibreHardwareMonitorLib 经 PawnIO 读取）、内存、NVIDIA GPU（`nvidia-smi`：占用率、温度、显存）、网络速率（psutil）、前台窗口、系统信息
- **QQ / Discord 通知镜像**：通过 `UserNotificationListener`（pywinrt）读取 Windows Toast，按应用名 / AUMID 自动识别 QQ 与 Discord；`--all` 可镜像所有应用。Discord 需在客户端设置中开启桌面通知，并关闭 Windows 专注助手 / 勿扰拦截
- `--demo` 演示模式：假遥测 + 每 7–13 秒随机推送 QQ / Discord 消息，没有电脑或没开这些应用也能直接看效果
- 电脑端控制台输出与 `--help` 文字同样随系统语言自动切换中 / 英文（`BANANADECK_LANG=zh|en` 可覆盖）
- exe 已内置 Python 运行时与全部依赖；源码模式 `bananadeck_pc.py` + `requirements.txt` 仅供开发调试

**掌机端（RG DS Plus / RG DS）**

- 纯 C++17 原生应用，静态链接（musl），Zig 交叉编译，单文件约 9.4 MB，不依赖 SDL / GTK / Python
- 直接通过 DRM/KMS dumb buffer 驱动 `DSI-2`（上屏）和 `DSI-1`（下屏），软件 RGBA 画布 1024×1536 一次合成再裁切上屏
- **RG DS 自适应**：同一份程序同时支持 RG DS Plus（1024×768 双屏）与 RG DS（640×480 双屏，4 英寸 IPS）。启动时从 KMS 读取两块 DSI 面板的真实分辨率，逻辑布局仍按 1024×768 绘制，输出时若不是 1024×768 则按面积平均缩放到实际面板分辨率（640×480 正好 5/8）；触摸输入按 raw 范围自动映射回 1024×768 逻辑坐标，按键、触摸、主题切换与电脑端协议完全一致，不需要另装版本
- 自绘 TrueType 文字（stb_truetype，按码点回退中英文字体），直角卡片（2px 描边 + 2px 硬阴影）、环形仪表、像素风图标全部程序绘制；中文自动做标点避头尾换行，英文按单词断行
- 内置纯 C++ QR 码编码器（字节模式、纠错级别 M、1–6 版本自动、8 掩码择优），无外部依赖；连接与设置页二维码即由它现场生成
- 运行时通过主题选择菜单切换全部已加载主题（内置 3 套 + 自定义主题），背景缓存即时重建
- 纯色平面背景缓存 + 按行扫描光栅化 + 图片解码缓存，实测绘制约 12–30 ms/帧（主题菜单打开时约 26 ms）

---

## 掌机安装

发布包（二选一；GitHub Releases 也提供现成下载：<https://github.com/acggxx/BananaDeck/releases/latest>，对应文件名 `BananaDeck-1.0.3-aarch64.zip`、`BananaDeck-1.0.3-root-drop.zip`、`BananaDeck-PC-1.0.3.zip`、`BananaDeck-1.0.3-all-in-one.zip`）：

> **RG DS Plus（1024×768）与 RG DS（640×480）通用同一份 aarch64 包**：显示分辨率自动探测缩放，无需分别打包。

- `dist/BananaDeck-1.0.3-直接放根目录.zip`：**最省事**。解压后把里面的内容原样放到掌机数据分区根目录（能看到 `roms/` 的那一层，一般是 `/data`）即可，包内自带 `BananaDeck/`、`roms/ports/BananaDeck.sh` 和 `roms/ports/images/BananaDeck.png`，不用跑 `install.sh`：

  ```sh
  scp BananaDeck-1.0.3-直接放根目录.zip root@<掌机IP>:/data/
  ssh root@<掌机IP>
  cd /data && unzip -o BananaDeck-1.0.3-直接放根目录.zip
  ```

- `dist/BananaDeck-1.0.3-aarch64.zip` / `dist/BananaDeck-1.0.3-直接放根目录.zip`：安装脚本版。解压到任意目录后执行 `sh install.sh`，效果相同：

  ```sh
  scp BananaDeck-1.0.3-aarch64.zip root@<掌机IP>:/tmp/
  ssh root@<掌机IP>
  cd /tmp && unzip -o BananaDeck-1.0.3-aarch64.zip
  sh install.sh
  ```

  两个包最终都会得到：

  - `/data/BananaDeck/`（可执行文件、字体、电脑端脚本/独立 exe、截图；已有的 `token.txt` / `host.txt` / `theme.txt` 会保留）
  - `/data/roms/ports/BananaDeck.sh`（Ports 入口）
  - `/data/roms/ports/images/BananaDeck.png`

2. 回到掌机桌面：**Ports 栏** → **BananaDeck**。首次进入如果 Ports 列表没刷新，退出再进一次菜单或重启掌机即可。

3. 电脑端（Windows）运行代理：解压 `dist/BananaDeck-PC-1.0.3.zip`，双击 `BananaDeck-PC.bat`。**无需安装 Python、pip 或任何运行库**，exe 已内置运行时、psutil、Pillow、WinRT 通知组件与 CPU 温度库 LibreHardwareMonitorLib（整个程序约 30 MB，直接调用同目录 `BananaDeck-PC.exe`）。想先看演示：双击 `BananaDeck-PC-demo.bat`，或在掌机端选「连接」页查看指引。

4. 要求掌机和电脑在**同一个 Wi-Fi / 局域网**；Windows 防火墙首次弹窗请允许 `BananaDeck-PC.exe` 的**专用网络**访问（UDP 47820 + TCP 47821）。

> **通知权限**：Windows 11 需要在「设置 → 隐私和安全性 → 通知」里允许 `BananaDeck-PC.exe` 访问通知（首次运行代理会自动弹授权申请），这是 QQ 消息镜像的前提。未授权时状态面板照常工作，QQ 消息不会镜像。
>
### 可选配置

| 文件（掌机 `/data/BananaDeck/`） | 作用 |
| --- | --- |
| `token.txt` | 配对码。写入后电脑端也要用 `--token <同一个码>` 启动，否则掌机显示「需要配对码」并拒绝连接 |
| `host.txt` | 固定电脑地址，例如 `192.168.5.19` 或 `192.168.5.19:47821`；不写则自动发现 |
| `theme.txt` | 主题 `id`：`pink`（默认）/ `blue` / `black` / `cyber-green`，或 `themes/` 中自定义主题的 `id`。在主题选择菜单里确认后自动写入，也可手动编辑 |

电脑端同名参数：`--token CODE`、`--port 47821`、`--disco-port 47820`、`--interval 1`、`--all`。

---

## 按键与触摸

| 操作 | 功能 |
| --- | --- |
| `A` / `L1` / `R1` | 切换下屏页面（概览 ⇄ 连接） |
| `B` | 在连接页时返回概览；在概览页时退出应用 |
| `Y` | 清空上屏消息并通知电脑端清空 |
| `X` | 立即重新搜索电脑（重新广播 who） |
| `SELECT` | 打开主题选择菜单；菜单内再次按下可预览下一个主题，`←/→` 同行切换、`↑/↓` 上下跨行（自动翻页），`A` 确认，`B` 取消 |
| 音量键 `+` / `−` | 应用运行期间调节双屏亮度（两屏同步，步进 5%，按住连调，自动保存；退出后恢复系统音量键） |
| `START` / `MODE` | 退出应用 |
| 触摸下屏底部「概览 / 连接」页签 | 切换页面 |
| 触摸下屏底部「主题 · 当前主题名」按钮 | 打开主题选择菜单（等同 `SELECT`）；菜单内触摸卡片直接选中并应用 |

> 键码沿用 BananaOS 的 `retrogame_joypad` 映射：物理 A 为 `BTN_EAST (305)`、物理 B 为 `BTN_SOUTH (304)`。
>
> 音量键来自 `gpio-keys-volume`：BananaDeck 运行时独占该设备，按下后下屏会短暂显示亮度条，并同步写入 `/sys/class/backlight/backlight{0,1}` 与 BananaOS 的 `/data/banana/backlight`；退出应用（或异常退出）后设备自动释放，音量键恢复调音量。

---

## 目录结构

```text
BananaDeck/
├── README.md                 中文说明（本文件）
├── README.en.md              English README
├── docs/screenshots/         效果图（三套主题预览 + 上/下屏/连接页，由宿主渲染器生成）
├── device/                   掌机端（C++17，交叉编译为 aarch64 静态 ELF，RG DS Plus / RG DS 自适应）
│   ├── src/
│   │   ├── main_device.cpp   设备入口：显示、输入、主循环、--probe / --dump、语言检测
│   │   ├── main_host.cpp     Windows 宿主渲染器：生成 top/bottom/preview/connect/settings 截图（--lang zh|en）
│   │   ├── app.cpp/.h        UI：上屏时钟 + 消息，下屏概览 / 连接页，背景缓存
│   │   ├── ui_kit.cpp/.h     共享 UI 组件：Surface / Chip / Button / IconTile / Footer 等
│   │   ├── theme.cpp/.h      自定义主题引擎：JSON 解析、内置/自定义主题注册、样式与布局
│   │   ├── canvas.cpp/.h     软件 RGBA 画布 + stb_truetype 文字 + stb_image 壁纸 + 形状/环形/折线 + 中英换行
│   │   ├── qrcode.cpp/.h     纯 C++ QR 码编码器（字节模式 / 纠错 M / 自动掩码）
│   │   ├── i18n.h            中英文切换与系统语言检测
│   │   ├── drm.cpp/.h        DRM/KMS 双面板：dumb buffer、SETCRTC、PAGE_FLIP、按实际面板分辨率缩放
│   │   ├── input.cpp/.h      evdev：手柄 / 触摸，恢复 tpctrl
│   │   ├── net.cpp/.h        UDP 发现 + TCP 长连接、JSON 协议
│   │   ├── json.h            轻量 JSON 解析
│   │   ├── model.h           共享状态模型（Shared / State / Notify）
│   │   └── util.h            颜色 / 主题 / 时间 / 数值格式化
│   ├── third_party/          stb_truetype.h (v1.28, MIT)、stb_image.h (v2.x, MIT / Public Domain)
│   ├── assets/fonts/         PixelifySans-Medium.ttf、fusion-pixel-12px-proportional-zh_hans.ttf
│   ├── images/BananaDeck.png 应用图标（256×256）
│   ├── launch.sh             Ports / Store 启动脚本（处理 /run/banana/panel-off）
│   └── ports/BananaDeck.sh   Ports 入口
├── pc/
│   ├── BananaDeck-PC.exe     Windows 独立代理（免 Python，打包产物）
│   ├── bananadeck_pc.py      Windows 电脑端源码（开发 / 排障用）
│   ├── requirements.txt      源码模式依赖：psutil + pywinrt（通知）+ Pillow
│   ├── BananaDeck-PC.bat     双击启动（调用独立 exe）
│   ├── BananaDeck-PC-demo.bat 双击演示模式
│   ├── lhm/                  LibreHardwareMonitorLib.dll 等（CPU 温度读取，MPL-2.0，含 NOTICE）
│   └── README-PC.txt         电脑端说明
├── themes/                   社区自定义主题：_template/ 模板与示例主题；registry.json 为索引
├── docs/CUSTOM_THEMES.md     自定义主题开发与上传指南
├── tools/validate_theme.py   主题包校验与 registry.json 生成 / 新鲜度检查
├── tools/package.py          打包脚本：生成 aarch64 安装包、直接放根目录包与 PC 包
├── tools/build_pc_exe.py     构建 BananaDeck-PC.exe（PyInstaller，仅构建机需要）
├── tools/qa/                 真机 QA 工具：vpad.py（uinput 虚拟手柄）、device_qa.sh（端口启动 + 按键注入 + 抽帧）
├── dist/                     打包产物
└── build/                    编译产物（bananadeck-arm、bananadeck_host.exe、效果图）
```

---

## 协议（局域网，newline-delimited JSON）

**UDP 47820 · 发现**

- 电脑端每 2 秒向 `255.255.255.255` 及各网卡广播地址发送 beacon：
  `{"app":"bananadeck","proto":1,"name":"<主机名>","ip":"192.168.5.19","port":47821,"disco":47820,"token":false,"ver":"1.0.3"}`
- 掌机每 2 秒广播 `{"q":"bananadeck.who","proto":1}`；电脑端收到后立即回一条单播 beacon。掌机侧 beacon 15 秒过期。

**TCP 47821 · 数据**

| 方向 | 消息 |
| --- | --- |
| 掌机 → 电脑 | `{"t":"hello","proto":1,"device":"RG DS Plus","token":"..."}` |
| 电脑 → 掌机 | `{"t":"welcome","proto":1,"name":"<主机名>","ver":"1.0.3"}` 或 `{"t":"denied","why":"token"}` |
| 电脑 → 掌机 | 每 `--interval` 秒（默认 1 s）：`{"t":"state","cpu":{...},"mem":{...},"gpu":{...},"net":{...},"sys":{...},"apps":{"qq":n,"discord":k},"notifies":[...]}` |
| 电脑 → 掌机 | 新消息即时：`{"t":"notify","id":...,"app":"qq"|"discord","title":"...","body":"...","ts":...}` |
| 掌机 → 电脑 | `{"t":"ping","ts":...}` → `{"t":"pong","ts":...}`（每 5 秒） |
| 掌机 → 电脑 | `{"t":"cmd","op":"clear_notify"}` / `{"t":"cmd","op":"demo_notify"}` |

`state.cpu`：`{pct, cores[], temp?, freq?, name?}`；`state.mem`：`{pct, used, total}`（字节）；`state.gpu`：`{name, pct, temp, used, total, mem_pct}`（无 N 卡时为 `null`）；`state.net`：`{down, up}`（字节/秒）；`state.sys`：`{host, os, uptime, fg}`。

---

## 从源码构建

依赖 [Zig](https://ziglang.org/)（自带 clang 与 musl 交叉工具链，无需单独安装 GCC / 交叉编译器）。

```sh
# 掌机端（ARM64 静态 ELF）
zig c++ -std=c++17 -O2 -target aarch64-linux-musl -static \
  -I device/src -I device/third_party \
  device/src/main_device.cpp device/src/app.cpp device/src/ui_kit.cpp device/src/theme.cpp device/src/canvas.cpp \
  device/src/drm.cpp device/src/input.cpp device/src/net.cpp device/src/qrcode.cpp \
  -o build/bananadeck-arm

# Windows 宿主渲染器（生成效果图，--lang 可出英文版）
zig c++ -std=c++17 -O2 -I device/src -I device/third_party \
  device/src/main_host.cpp device/src/app.cpp device/src/ui_kit.cpp device/src/theme.cpp device/src/canvas.cpp device/src/qrcode.cpp \
  -o build/bananadeck_host.exe
./build/bananadeck_host.exe --fonts device/assets/fonts --out build/shots_fusion --lang zh

# 电脑端独立 exe（仅构建机需要：pip install pyinstaller pillow psutil + pc/requirements.txt）
python tools/build_pc_exe.py

# 打包（PC 包会包含 build/BananaDeck-PC.exe）
python tools/package.py
```

掌机真机调试参数：

- `./bananadeck --probe --seconds 8`：不初始化 DRM / 输入（SSH 直跑也能用），只验证网络与渲染耗时，每帧打印 `[probe] conn=1 pc=...`
- `./bananadeck --dump /tmp/qa --dump-every 2`：运行中每 2 秒把上 / 下屏画布写成 `top.bmp` / `bottom.bmp`，用于远程确认双屏实际画面

从电脑远程启动（无需手动点 Ports 菜单，BananaOS 菜单会释放 DRM master）：

```sh
printf '%s\n' /data/roms/ports/BananaDeck.sh > /run/banana/launch
```

---

## 常见问题

- **掌机一直「正在寻找电脑…」**：确认在同一局域网、电脑端已启动、防火墙放行 UDP 47820 / TCP 47821。可在 `/data/BananaDeck/host.txt` 写死电脑 IP（如 `192.168.5.19`）跳过广播发现。
- **显示「需要配对码」**：掌机 `/data/BananaDeck/token.txt` 与电脑端 `--token` 不一致或电脑端未带 `--token`。
- **GPU 为空**：仅支持 NVIDIA（`nvidia-smi` 在 PATH 中）；核显 / AMD 卡时 GPU 卡片显示 `--`，其余功能不受影响。
- **CPU 温度显示 `--°C`**：Windows 版 psutil 没有温度接口，电脑端改用内置的 LibreHardwareMonitorLib 读取 CPU 封装传感器，需要电脑装有 PawnIO 驱动（管理员终端执行 `winget install namazso.PawnIO`，装完重新打开电脑端；个别机器还需以管理员身份运行 exe）。驱动缺失时只有 CPU 温度保持 `--°C`，其余指标不受影响。Linux 主机直接走 psutil，无需驱动。
- **没有 QQ / Discord 消息**：① 两者都依赖 Windows 通知访问权限——在「设置 → 系统 → 通知」允许 BananaDeck-PC.exe，或重新运行 `BananaDeck-PC.bat` 按提示授权；Discord 还需在客户端「设置 → 通知」里开启桌面通知，并关闭 Windows 专注助手 / 勿扰；② 先用 `BananaDeck-PC.exe --demo` 验证卡片显示。
- **界面语言不对**：默认跟随系统——掌机读 `/data/banana/settings.conf` 的 `language`（`zh-*` 中文，其它英文），电脑端读 Windows 显示语言；也可用环境变量 `BANANADECK_LANG=zh` 或 `en` 强制指定（掌机端在 `launch.sh` 前设置，电脑端可直接 `set BANANADECK_LANG=en`）。
- **更换主题**：`SELECT` 键或触摸下屏底部「主题」按钮打开主题选择菜单，按主题名与预览图挑选，确认后生效；也可手动改 `/data/BananaDeck/theme.txt` 为主题 `id` 后重启应用。自定义主题放入 `/data/BananaDeck/themes/<id>/`（或单个 `<id>.json`）即可，格式见 [docs/CUSTOM_THEMES.md](docs/CUSTOM_THEMES.md)。
- **RG DS 能用吗**：可以，直接安装同一份 aarch64 包（`BananaDeck-1.0.3-aarch64.zip` 或 `BananaDeck-1.0.3-直接放根目录.zip`）。程序会从 DRM 读取 RG DS 的 640×480 双面板并按 5/8 缩放 1024×768 逻辑布局，触摸坐标自动归一化，其余功能与 RG DS Plus 相同；日志里会出现 `panel DSI-2 640x480` / `panel DSI-1 640x480` 以及 `logical 1024x768 -> panel 640x480` 字样。
- **日志**：掌机 `/data/BananaDeck/bananadeck.log`；电脑端直接输出在终端。

## 贡献者

- [@acggxx](https://github.com/acggxx) — 项目作者
- [@Majirefy](https://github.com/Majirefy) — 共享 UI Kit 与界面布局重构（PR #1）
- [@zjz1012](https://github.com/zjz1012) — 自定义主题与可配置布局系统（PR #2）

## 许可

- 本项目代码：MIT
- `stb_truetype.h`：MIT（公共领域双许可）
- `stb_image.h`：MIT / Public Domain 双许可（社区主题壁纸解码使用）
- `PixelifySans-Medium.ttf`：SIL OFL 1.1
- `fusion-pixel-12px-proportional-zh_hans.ttf`（缝合像素字体）：SIL OFL 1.1，许可文本见 `device/assets/fonts/OFL-fusion-pixel.txt`
- `pc/lhm/` 内的 LibreHardwareMonitorLib / HidSharp（v0.9.6）：Mozilla Public License 2.0，许可文本与说明见 `pc/lhm/LICENSE-LibreHardwareMonitor.txt`、`pc/lhm/NOTICE.txt`
