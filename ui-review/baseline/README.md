# BananaDeck · UI Review 01（基线）

这是 fork 当前界面的完整底片，用于后续做组件统一、布局约束和配色扩展前对照。
**没有改产品源码，也没有改产品视觉。** 所有图都由真实 `device/src/app.cpp` 的 `App::draw` 离屏渲染。

- 基线：`main` @ `7340613`
- 生成日期：2026-12-17
- 渲染时刻：2026-12-15 21:36:32（固定时间，保证可重复）
- 分辨率：单屏 1024×768；双屏合看 1024×1536（上 / 下直接拼接）
- 配置：中文 / English × 粉色 / 蓝色 / 黑色(EVA)
- 总量：102 张 = 17 张画面 × 2 语言 × 3 配色

## 从哪里看

| 入口 | 是什么 |
| --- | --- |
| **[index.html](./index.html)** | **主入口**：全部 102 张，顶部切配色 / 语言，点击放大。浏览器直接打开本地文件即可，不需要起服务器。含 14 张状态面板 + 3 张双屏合看，以及「首轮观察」。 |
| [components/index.html](./components/index.html) | **下一稿**：25 个可逐个审核的 UI 组件 + 上下屏版式线框 + 间距表。 |
| [sheets/overview-zh-pink.png](./sheets/overview-zh-pink.png) | 一页看主界面 4 个面：上屏、概览、连接与设置、搜索中（粉色 / 中文）。 |
| [sheets/themes-zh.png](./sheets/themes-zh.png) | 同一张双屏画面在 粉 / 蓝 / 黑(EVA) 三套现有配色下的对照。 |
| [screens/](./screens/) | 原始 PNG，按 `screens/<lang>/<theme>/<shot>.png` 存放。 |

`index.html` 顶部工具条有两组分段控件：**粉色 / 蓝色 / 黑色**、**中文 / English**。点击任意一张图可放大；`Esc`、点背景或右上角 `×` 关闭。`#笔记` 里的观察直接基于逐图对照 + 读代码，不是设计定稿。

## 画面索引

上屏（`#top`，与下屏当前页签无关，5 个状态）：

| id | 内容 |
| --- | --- |
| `top_connected_notifications` | 已连接，3 条通知（Discord / 微信 / QQ） |
| `top_new_notification` | 新消息到达后的 4 秒高亮 |
| `top_connected_empty` | 已连接，但暂无消息 |
| `top_searching` | 未连接，正在寻找电脑 |
| `top_pairing_required` | 未连接，配对码不正确 |

下屏 p0 · 电脑状态（`#overview`，3 个状态）：

| id | 内容 |
| --- | --- |
| `bottom_overview_connected` | 已连接，完整指标 + 网络曲线 + 系统信息 |
| `bottom_overview_offline` | 未连接且还没有任何数据（`--`） |
| `bottom_overview_offline_retained` | 未连接但 State 里保留着上次指标（当前代码可达） |

下屏 p1 · 连接与设置（`#connect`，5 个状态）：

| id | 内容 |
| --- | --- |
| `bottom_connect_connected` | 已连接：全宽主机信息卡 + 3 列功能 / 二维码卡 |
| `bottom_connect_searching_beacon` | 搜索中，发现 1 台 |
| `bottom_connect_two_beacons` | 搜索中，发现 2 台（列表最多画 2 行） |
| `bottom_connect_searching_empty` | 搜索中，尚未发现 |
| `bottom_connect_pairing_required` | 需要配对码 |

叠加层（`#osd`，1 个状态）：

| id | 内容 |
| --- | --- |
| `bottom_brightness_osd` | 60% 亮度 OSD 叠在已连接的概览上（1.4 秒后消失） |

双屏合看（`#previews`，3 个组合）：

| id | 内容 |
| --- | --- |
| `preview_connected` | 上屏 + 下屏 p0 已连接 |
| `preview_connect_connected` | 上屏 + 下屏 p1 已连接 |
| `preview_connect_searching` | 上屏 + 下屏 p1 搜索中（发现 1 台） |

## 首轮观察（详见 index.html 的 #notes）

1. `faceFor()` 是按字符串里是否包含非 ASCII 选择主字体，不是按语义角色；英文里带 `·` / `…` 的串整串切到 Fusion Pixel（`app.cpp:51`）。
2. 英文界面的 `Connected` 标签边框少算了约 6px，文字溢出边框、几乎贴到右侧 IP；这是这轮最明确的溢出问题（`app.cpp:115` vs `app.cpp:891–894`）。
3. 外边距 40 / 984 很一致，但内部列宽和间距有多套（560+20+364、304×3+16×2、572+20+352、页签 120 vs 主题 chip 116 等）。
4. 图标盒有 44 / 56 / 96 / 46 等尺寸，品牌时钟无底框；`drawIcon()` 内按 kind 写死坐标，图形光学大小不统一。
5. 基础图形有复用（`hardBox` / chip / keycap），但形态各写各的：chip 阴影 3、键帽 2、标签 0；页脚主题色块是手画 18×18 方块，不是组件。
6. 对比度：白色通知字形对 QQ 2.58:1、微信 2.07:1（大字也低于 3:1）；粉色 `TEXT_FAINT` / `ACCENT` 对 `BG` 只有 4.24 / 4.23:1。蓝、黑两套余量充足。
7. 状态语义：空消息和连接页底部都常驻 `Y 清除消息` 提示；断线后概览不清指标，会画出「未连接但仍是旧数值」。
8. 配色 token 已在 `device/src/util.h`，但仍有纯白 / 纯黑等硬编码；二维码与链接仍指向 `acggxx/BananaDeck`（fork 的地址要不要换属于产品决定）。

## 重新生成

```sh
bash ui-review/regenerate.sh
# 如果系统 python3 没有 Pillow，可显式指定：
PYTHON=/path/to/python3 bash ui-review/regenerate.sh
```

脚本 = 编译 `ui-review/source/main_review.cpp`（链接真实 `app.cpp` / `canvas.cpp` / `qrcode.cpp`）→ 运行离屏渲染 → `postprocess.py` 把 BMP 转 PNG、校验 102 个文件、生成两张总览板。需要 `zig` 在 PATH 与带 Pillow 的 Python 3。

注意：`index.html` 的画面清单和说明是静态手写的，不是自动根据产物生成；若新增 / 删除画面，需要同时更新 `index.html` 的 figure 和 `ui-review/source/postprocess.py` 里的 `STATE_SHOTS` / `PREVIEW_SHOTS`。

## 目录

```
ui-review/
├── index.html              主入口，全界面图鉴 + 首轮观察
├── README.md
├── regenerate.sh           重跑整套：编译 / 渲染 / 校验 / 总览板
├── screens/                102 张 PNG（zh|en / pink|blue|black / shot.png）
├── sheets/                 两张展示用总览板
└── source/
    ├── main_review.cpp     离屏渲染器（测试状态、中文/英文、3 主题）
    └── postprocess.py      BMP→PNG、资源校验、总览板生成
```

本目录不参与设备构建，也没有动 `device/`、`pc/`、`VERSION` 或既有文档。
