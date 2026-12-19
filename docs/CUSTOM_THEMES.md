# BananaDeck 自定义主题开发与上传指南

BananaDeck 支持在掌机 `/data/BananaDeck/themes/` 目录下加载外部自定义主题，无需重新编译 C++ 程序。用户可自由定制**配色、圆角/描边/阴影风格、渐变或自定义壁纸、自定义字体、上/下屏布局**，并通过 PR 上传到仓库的 `themes/` 目录与社区分享。

---

## 1. 快速开始（5 分钟做一个主题）

1. 复制模板目录：
   ```sh
   cp -r themes/_template themes/my-theme
   ```
2. 编辑 `themes/my-theme/theme.json`，修改 `id`（需与文件夹名一致）、`name`、`author` 与 `colors`。
3. 校验主题配置（同时确认 `registry.json` 是否同步）：
   ```sh
   python3 tools/validate_theme.py themes/my-theme
   ```
4. 使用宿主渲染器在电脑上预览效果（无需真机；输出目录会自动创建）：
   ```sh
   # Windows 产物为 build/bananadeck_host.exe；Linux / macOS 为 build/bananadeck_host
   ./build/bananadeck_host.exe --fonts device/assets/fonts --theme themes/my-theme --out build/preview-my-theme --lang zh
   ```
   会在 `build/preview-my-theme/` 下生成 `top.bmp`、`bottom.bmp`、`preview.bmp`、`connect.bmp`、`settings.bmp`、`top-offline.bmp`。若目录无法创建或文件写入失败，宿主渲染器会打印错误并返回非零退出码。

> 宿主渲染器可用 Zig 直接构建（需要把 `theme.cpp` 一并编入）：
> ```sh
> zig c++ -std=c++17 -O2 -I device/src -I device/third_party \
>   device/src/main_host.cpp device/src/app.cpp device/src/ui_kit.cpp device/src/theme.cpp \
>   device/src/canvas.cpp device/src/qrcode.cpp -o build/bananadeck_host.exe
> ```

---

## 2. 安装到掌机

将整个主题文件夹复制到掌机的 `/data/BananaDeck/themes/` 目录即可：

```text
/data/BananaDeck/themes/my-theme/
├── theme.json
├── preview.png       # 可选：主题选择菜单里显示的预览图（建议 16:9 或裁剪居中）
├── bg_top.png        # 可选
├── bg_bottom.png     # 可选
└── fonts/            # 可选
```

> 仓库 `themes/` 根目录下的索引文件 `registry.json` 会被程序跳过，不会当作主题加载；单文件主题需要显式写出 `id` 且与文件名一致。

重启 BananaDeck 后，按 `SELECT` 键或点击下屏底部「主题」按钮会打开**主题选择菜单**，里面按主题名和预览图列出所有已加载主题；用方向键或再次按 `SELECT` 预览，`A` 确认、`B` 取消，也可直接触摸卡片选中。确认后自动保存到 `/data/BananaDeck/theme.txt`，重启后恢复。`theme.txt` 中保存的是主题 `id`，内置主题为 `pink` / `blue` / `black` / `cyber-green`，自定义主题为其 `id`。

---

## 3. `theme.json` 配置说明（Schema v1）

### 3.1 元信息与继承
- `schema`: 固定填 `1`（其他值会拒绝加载）
- `id`: 唯一标识（仅小写字母、数字、`-`、`_`，需与目录名一致，不能与内置 `pink`/`blue`/`black` 重名）
- `version`: 语义化版本号（如 `"1.0.0"`），更新主题时递增
- `min_app_version`: 最低应用版本，`X.Y.Z` 语义化版本格式（当前应用版本为 `1.0.2`，自定义主题至少填 `1.0.1`）
- `name`: `{ "zh": "中文名", "en": "English Name" }`
- `preview`: 可选，主题选择菜单里的预览图相对路径（默认 `preview.png`，必须位于主题目录内）；找不到时菜单会用主题配色生成一张示意预览
- `base`: 继承的内置主题（`"pink"` / `"blue"` / `"black"`），未填写的颜色会自动继承

### 3.2 颜色（`colors`）
支持 `#RRGGBB` 或 `#RRGGBBAA`（带透明度，适合搭配壁纸做半透明卡片）：
- 背景：`bg`、`bg_top`、`bg_bot`
- 卡片层级：`surface`、`surface2`、`surface3`
- 强调与文字：`accent`、`accent_soft`、`on_accent`、`text`、`text_dim`、`text_faint`
- 线条与边框：`line`、`border`、`shadow`
- 语义状态：`ok`、`blue`、`warn`、`err`、`qq`、`wechat`、`discord`

### 3.3 视觉风格（`style`）
```json
"style": {
  "radius": 10,
  "border_width": 2,
  "shadow_offset": 4,
  "shadow_enabled": true,
  "accent_bar_height": 5
}
```
- `radius`: `0` 为原版直角像素风（默认），`1–24` 为圆角卡片
- `border_width`: 描边粗细（`0–6`，默认 `2`）
- `shadow_offset`: 硬阴影偏移（`0–12`，默认 `2`，与内置像素阴影一致），`shadow_enabled: false` 可关闭阴影
- `accent_bar_height`: 卡片顶部彩色强调条高度（`0–12`，默认 `4`，`0` 为隐藏）；圆角卡片上强调条会沿顶边圆角裁剪

> 内置 `pink` / `blue` / `black` 使用 `radius=0, border_width=2, shadow_offset=2, accent_bar_height=4`，与旧版像素网格渲染保持像素级一致。

### 3.4 背景（`background`）
- 纯色：`"type": "solid"`（使用 `colors.bg`）
- 垂直渐变：`"type": "gradient"`（整幅双屏画布从 `colors.bg_top` 连续渐变到 `colors.bg_bot`，上下屏之间没有接缝）
- 自定义壁纸：
  ```json
  "background": {
    "type": "image",
    "top": "bg_top.png",
    "bottom": "bg_bottom.png",
    "dim": 0.35
  }
  ```
  支持 PNG/JPG/BMP，自动按 1024×768 居中裁切铺满，`dim`（`0.0–0.9`）用于压暗壁纸提升文字可读性。`bottom` 省略时复用 `top`。
  - 路径必须是主题目录内的相对路径，**禁止绝对路径和 `..` 越界**。
  - 运行时为避免 OOM 限制单张图片 ≤ 16 MB 且解码像素 ≤ 1600 万（约 4096×4096）；超出会跳过该背景图。

### 3.5 自定义字体（`fonts`）
```json
"fonts": {
  "latin": "fonts/latin.ttf",
  "cjk": "fonts/cjk.ttf"
}
```
路径必须是主题目录内的相对路径，留空则使用默认字体。运行时单个字体文件上限 32 MB；加载失败会回退默认字体。

### 3.6 可配置布局（`layout`）
- **上屏预设（`layout.top.preset`）**：
  - `"split"`（默认）：左时钟状态 + 右消息列表
  - `"clock_center"`：居中大时钟 + 底部紧凑状态条/最新消息横幅
- **上屏组件开关（`layout.top.widgets`）**：
  ```json
  "layout": {
    "top": {
      "preset": "split",
      "widgets": {
        "clock": { "visible": true },
        "status": { "visible": true },
        "messages": { "visible": true }
      }
    }
  }
  ```
  `clock` / `status` / `messages` 三个开关在 `split` 与 `clock_center` 两种预设下都会生效：关闭时钟将隐藏时钟与日期，关闭状态隐藏连接摘要卡，关闭消息隐藏消息列/消息横幅。`clock_center` 下若消息开启且有新消息则显示最新一条消息横幅，否则在开启状态时显示居中状态条。
- **下屏预设（`layout.bottom.preset`）**：
  - `"default"`：3 仪表卡（CPU/内存/GPU）+ 2 宽卡（网络/系统）
  - `"no_gpu"`：2×2 布局（CPU/内存大卡 + 网络/系统，适合核显/轻薄本）
- **下屏自由组件（`layout.bottom.widgets`）**：
  提供非空 `widgets` 数组时覆盖 `preset`。每个组件包含：
  - `type`：`cpu` / `mem` / `gpu` / `net` / `sys`
  - `style`：`cpu` / `mem` / `gpu` 支持 `gauge`（环形，默认）或 `bar`（进度条）；`net` 固定为双色 sparkline（可写 `spark`），`sys` 固定为列表（可写 `list`）
  - `x, y, w, h`：整数坐标，相对下屏 1024×768 画布；必须满足 `x >= 0, y >= 0, w > 0, h > 0, x + w <= 1024, y + h <= 768`（建议内容落在安全区 `x: 40..984, y: 98..674`）
  - `visible`：可选布尔值，`false` 跳过该组件

  示例：
  ```json
  "bottom": {
    "preset": "default",
    "widgets": [
      { "type": "cpu", "style": "bar", "x": 40, "y": 114, "w": 304, "h": 304 },
      { "type": "mem", "style": "bar", "x": 360, "y": 114, "w": 304, "h": 304 },
      { "type": "gpu", "style": "bar", "x": 680, "y": 114, "w": 304, "h": 304 },
      { "type": "net", "x": 40, "y": 434, "w": 464, "h": 238 },
      { "type": "sys", "x": 520, "y": 434, "w": 464, "h": 238 }
    ]
  }
  ```

---

## 4. 上传与更新到社区仓库

1. Fork 本仓库，在 `themes/<你的主题id>/` 放入 `theme.json` 及所需资源（单主题包不超过 5 MB，`theme.json` 不超过 256 KB；所有资源路径必须位于主题目录内，不能使用绝对路径或 `..`）。
2. 校验并更新索引（`registry.json` 里的 `theme_json_sha256` 与主题列表必须保持最新）：
   ```sh
   python3 tools/validate_theme.py themes --build-registry
   ```
   提交前可用下面的命令确认索引没有过期：
   ```sh
   python3 tools/validate_theme.py themes --check-registry
   ```
3. 提交 Pull Request；GitHub Actions 会自动运行校验并检查 `themes/registry.json` 是否与主题内容一致（忽略 `updated_at`）。
4. **后续更新主题**：修改 `themes/<你的主题id>/` 下的文件并递增 `version`（例如 `1.0.0` → `1.0.1`），重新运行 `--build-registry` 更新索引，再次提交 PR 即可。
