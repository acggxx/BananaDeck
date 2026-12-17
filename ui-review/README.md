# BananaDeck · UI Review 02（v0.4 微调）

v0.3 的组件与版式规范已经写入产品代码，并完成 v0.4 微调。这个目录把实现后的 **全部界面** 重新渲染成 102 张图，并保留上一版基线做对照。

- 实现：`device/src/ui_kit.h` / `device/src/ui_kit.cpp` / `device/src/app.cpp`，以及新的底部触摸命中区（`device/src/main_device.cpp`）
- 基线：`main` @ `7340613`（实现前）
- 生成日期：2026-12-18
- 渲染时刻：2026-12-15 21:36:32（固定时间，保证可重复）
- 分辨率：单屏 1024×768；双屏合看 1024×1536（上 / 下直接拼接）
- 配置：中文 / English × 粉色 / 蓝色 / 黑色(EVA)
- 总量：102 张 = 17 张画面 × 2 语言 × 3 配色

## 从哪里看

| 入口 | 是什么 |
| --- | --- |
| **[index.html](./index.html)** | **主入口**：实现后的 102 张，顶部切配色 / 语言，点击放大。含 14 张状态面板 + 3 张双屏合看，以及「本轮改动」。 |
| [components/index.html](./components/index.html) | v0.3 规范：25 个组件、上下屏版式线框、间距表与评审记录。 |
| [baseline/index.html](./baseline/index.html) | 实现前的基线归档：同一构图下的旧界面，方便对照。 |
| [sheets/overview-zh-pink.png](./sheets/overview-zh-pink.png) | 一页看主界面 4 个面：上屏、概览、连接与设置、搜索中（粉色 / 中文）。 |
| [sheets/themes-zh.png](./sheets/themes-zh.png) | 同一张双屏画面在 粉 / 蓝 / 黑(EVA) 三套现有配色下的对照。 |
| [screens/](./screens/) | 实现后的原始 PNG，按 `screens/<lang>/<theme>/<shot>.png` 存放。 |

`index.html` 顶部工具条有两组分段控件：**粉色 / 蓝色 / 黑色**、**中文 / English**。点击任意一张图可放大；`Esc`、点背景或右上角 `×` 关闭。

## 这轮改了什么

- **可复用组件**：`ui_kit.h/.cpp` 提供 Surface、IconTile、Chip、Button、KeyHint、HeaderChip、SectionHeading、PageHeader 等，字号、阴影、边框与间距都来自同一套 token。
- **统一约束**：1024×768 屏、x=40 / 984 内容边、12 栏（64 + 16 栏沟）、24 屏边、60 顶栏 / 操作带、16 通用内边距。
- **上屏**：纯字标品牌、单个状态 chip、时钟去掉秒、消息卡保持三张（正文单行省略，统一 152 高 / 12 间距）、左下连接摘要底边与最后一条通知齐平（y=520–670）；上屏 Y 清消息提示已移除，下屏 footer 的热键仍保留。
- **下屏**：概览卡片 304×304 + 464×238；连接页整宽 944×160 + 三列 304×382，或 624×558 + 16 + 304×558；页签、主题、KeyHint 左对齐 / 右对齐按 120 宽按钮重排。
- **细节**：图标块档位 24/44、32/52、64/84（DeviceInfo 专用 96/116）；阴影统一 0 / 2；D05 去掉「操作系统」行；C02 的协议 chips 跟设备名同行右对齐；OSD 384×96 真正居中、无顶部色条。
- **输入**：`main_device.cpp` 的底部命中区更新为新按钮坐标（概览 40..160、连接 168..288、主题 296..416）。

### v0.4 微调

- 上屏三条通知卡实际测量同为 152px（190–341 / 354–505 / 518–669），现共用同一组常量；连接摘要卡从 y=522 调到 y=520，底边与最后一条通知完全齐平。上屏的 `Y 清消息` 提示整组移除。
- 连接页 C02 设备卡从 196 收到 160 高：116px 图标块与右侧 125px 文字块垂直中心对齐，顶 / 底留白与左外边距同为 18px（2px 边框 + 16px 内边距）。
- 空出来的高度给下面三张卡：三列从 304×346 拉高到 304×382，底边仍在 y=672；QR 内容自动垂直居中。

## 画面索引

上屏 `#top`（5 状态）：`top_connected_notifications`、`top_new_notification`、`top_connected_empty`、`top_searching`、`top_pairing_required`。

下屏 p0 · 电脑状态 `#overview`（3 状态）：`bottom_overview_connected`、`bottom_overview_offline`、`bottom_overview_offline_retained`。

下屏 p1 · 连接与设置 `#connect`（5 状态）：`bottom_connect_connected`、`bottom_connect_searching_beacon`、`bottom_connect_two_beacons`、`bottom_connect_searching_empty`、`bottom_connect_pairing_required`。

叠加层 `#osd`（1 状态）：`bottom_brightness_osd`。

双屏合看 `#previews`（3 组合）：`preview_connected`、`preview_connect_connected`、`preview_connect_searching`。

## 重新生成

```sh
bash ui-review/regenerate.sh
# 如果系统 python3 没有 Pillow，可显式指定：
PYTHON=/path/to/python3 bash ui-review/regenerate.sh
```

脚本 = 编译 `ui-review/source/main_review.cpp`（链接真实 `app.cpp` / `ui_kit.cpp` / `canvas.cpp` / `qrcode.cpp`）→ 运行离屏渲染 → `postprocess.py` 把 BMP 转 PNG、校验 102 个文件、生成两张总览板。需要 `zig` 在 PATH 与带 Pillow 的 Python 3。

注意：`index.html` 的画面清单和说明是静态手写的，不是自动根据产物生成；若新增 / 删除画面，需要同时更新 `index.html` 的 figure 和 `ui-review/source/postprocess.py` 里的 `STATE_SHOTS` / `PREVIEW_SHOTS`。

## 目录

```
ui-review/
├── index.html              主入口，实现后的全界面图鉴 + 本轮改动
├── README.md
├── regenerate.sh           重跑整套：编译 / 渲染 / 校验 / 总览板
├── screens/                102 张 PNG（zh|en / pink|blue|black / shot.png）
├── baseline/               实现前的原样归档（index.html + screens + sheets）
├── components/             v0.3 组件与版式规范（含历史评审记录）
├── sheets/                 两张展示用总览板
└── source/
    ├── main_review.cpp     离屏渲染器（测试状态、中文/英文、3 主题）
    └── postprocess.py      BMP→PNG、资源校验、总览板生成
```

## 验证范围

- 宿主端（macOS，arm64）编译并通过 `ui-review/regenerate.sh`；17×2×3 = 102 张 PNG 校验通过。
- `main_device.cpp` 已用 aarch64-linux-musl 交叉编译通过，但**还没有上真机**验证触摸与双屏呈现。
- 本目录不参与设备构建，新增的 `ui_kit` 已加入产品构建命令。
