# BananaDeck · UI Review 02

v0.3 的组件与版式规范已经写入产品代码，v0.4 微调与评审复查也已收口。这里只保留**可复现的渲染工具和两张总览板**；102 张全量对照图在本地生成，不进仓库。

- 实现：`device/src/ui_kit.h` / `ui_kit.cpp` / `app.cpp` / `main_device.cpp`
- 配置：中文 / English × 粉色 / 蓝色 / 黑色(EVA)，17 个画面，共 102 张
- 单屏 1024×768；双屏合看 1024×1536（上 / 下直接拼接）
- 渲染时刻固定为 2026-12-15 21:36:32，保证结果可重复

## 查看

| 入口 | 说明 |
| --- | --- |
| [sheets/overview-zh-pink.png](./sheets/overview-zh-pink.png) | 一页看主界面 4 个面：上屏、概览、连接与设置、搜索中（粉色 / 中文） |
| [sheets/themes-zh.png](./sheets/themes-zh.png) | 同一张双屏画面在 粉 / 蓝 / 黑(EVA) 三套配色下的对照 |
| `ui-review/screens/<lang>/<theme>/<shot>.png` | 运行 `regenerate.sh` 后在本地生成，已在 `.gitignore` 中 |

## 版式与组件要点

- **像素网格**：40px 页边距、944px 内容宽、12 栏（64 + 16 栏沟）、2px 描边、0 / 2 两档硬阴影、0 圆角。
- **间距**：4px 阶梯（4 / 8 / 12 / 16 / 24 / 32 / 40），卡片内边距统一 16pt，即 `ui::Inset = 18`（含 2px 边框）。
- **上屏**：纯字标品牌 + 单一状态 chip + 电量；状态点未连接时呼吸（连接中不静态）；时钟 `HH:MM`；三张消息卡（正文最多 2 行，统一 162 高 / 8 间距，y=190–692）；有消息时右下角显示 `Y 清除消息`，空态不显示；左下连接摘要卡底边与最后一条消息齐平。
- **下屏 p0**：三张 304×304 仪表卡 + 两张 464×238 信息卡；网络双色 sparkline 共用同一纵轴，离线无数据时不画线。
- **下屏 p1**：未连接时左侧 624×558 搜索卡（发现列表 + 三步指引 + 空余区呼吸雷达）与右侧 304×558 QR 卡；已连接时 944×160 设备卡 + 三张 304×382 卡片。
- **底部操作带**：页签 / 主题按钮左对齐，KeyHint 组右对齐到 984；键帽最小宽 40，键帽内边距 16，项距 8；触摸命中区与 `ui::FooterY` / `Margin` / `ButtonW` / `ButtonGap` 共用同一组常量。

## 重新生成

```sh
bash ui-review/regenerate.sh
# 没有 zig 或 Python Pillow 时显式指定：
ZIG=/path/to/zig PYTHON=/path/to/python bash ui-review/regenerate.sh
```

脚本依次：编译 `ui-review/source/main_review.cpp`（链接真实 `app.cpp` / `ui_kit.cpp` / `canvas.cpp` / `qrcode.cpp`）→ 离屏渲染 102 张 BMP → `source/postprocess.py` 转 PNG、校验 102 张尺寸、生成两张总览板。

依赖：Zig（自带 clang / musl 工具链）和带 Pillow 的 Python 3（`python -m pip install pillow`）。

## 目录

```
ui-review/
├── README.md
├── regenerate.sh           编译 / 渲染 / 校验 / 总览板
├── sheets/                 两张展示用总览板（已跟踪）
├── screens/                全量 102 张 PNG（本地生成，已忽略）
└── source/
    ├── main_review.cpp     离屏渲染器（状态、双语、3 主题）
    └── postprocess.py      BMP→PNG、尺寸校验、总览板生成
```

## 验证

- 宿主渲染器与 ARM64 交叉编译均通过；真机（RG DS Plus，1024×768 双屏）触摸、两页切换、主题切换与 `--probe` 帧耗时已实测。
- RG DS（640×480）沿用同一套 1024×768 逻辑布局与既有缩放路径，本次未改缩放与触摸映射。
