# BananaDeck 自定义主题开发与上传指南

BananaDeck 支持在掌机 `/data/BananaDeck/themes/` 目录下加载外部自定义主题，无需重新编译 C++ 程序。用户可自由定制**配色、圆角/描边/阴影风格、渐变或自定义壁纸、自定义字体、上/下屏布局**，并通过 PR 上传到仓库的 `themes/` 目录与社区分享。

---

## 1. 快速开始（5 分钟做一个主题）

1. 复制模板目录：
   ```sh
   cp -r themes/_template themes/my-theme
   ```
2. 编辑 `themes/my-theme/theme.json`，修改 `id`（需与文件夹名一致）、`name`、`author` 与 `colors`。
3. 校验主题配置：
   ```sh
   python3 tools/validate_theme.py themes/my-theme
   ```
4. 使用宿主渲染器在电脑上预览效果（无需真机）：
   ```sh
   ./build/bananadeck_host --fonts device/assets/fonts --theme themes/my-theme --out build/preview-my-theme --lang zh
   ```
   会在 `build/preview-my-theme/` 下生成 `top.bmp`、`bottom.bmp`、`preview.bmp`、`connect.bmp`、`settings.bmp`。

---

## 2. 安装到掌机

将整个主题文件夹复制到掌机的 `/data/BananaDeck/themes/` 目录即可：

```text
/data/BananaDeck/themes/my-theme/
├── theme.json
├── bg_top.png        # 可选
├── bg_bottom.png     # 可选
└── fonts/            # 可选
```

重启 BananaDeck 后，按 `SELECT` 键或点击下屏底部「主题」按钮即可切换到你的主题（自动保存到 `/data/BananaDeck/theme.txt`）。

---

## 3. `theme.json` 配置说明（Schema v1）

### 3.1 元信息与继承
- `schema`: 固定填 `1`
- `id`: 唯一标识（仅小写字母、数字、`-`、`_`，需与目录名一致，不能与内置 `pink`/`blue`/`black` 重名）
- `version`: 语义化版本号（如 `"1.0.0"`），更新主题时递增
- `name`: `{ "zh": "中文名", "en": "English Name" }`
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
- `radius`: `0` 为原版直角像素风，`1–24` 为圆角卡片
- `border_width`: 描边粗细（`0–6`）
- `shadow_offset`: 硬阴影偏移（`0–12`），`shadow_enabled: false` 可关闭阴影
- `accent_bar_height`: 卡片顶部彩色强调条高度（`0–12`，`0` 为隐藏）

### 3.4 背景（`background`）
- 纯色：`"type": "solid"`（使用 `colors.bg`）
- 垂直渐变：`"type": "gradient"`（从 `colors.bg_top` 渐变到 `colors.bg_bot`）
- 自定义壁纸：
  ```json
  "background": {
    "type": "image",
    "top": "bg_top.png",
    "bottom": "bg_bottom.png",
    "dim": 0.35
  }
  ```
  支持 PNG/JPG/BMP，自动按 1024×768 居中裁切铺满，`dim`（`0.0–0.9`）用于压暗壁纸提升文字可读性。

### 3.5 自定义字体（`fonts`）
```json
"fonts": {
  "latin": "fonts/latin.ttf",
  "cjk": "fonts/cjk.ttf"
}
```
路径相对于主题目录，留空则使用默认字体。

### 3.6 可配置布局（`layout`）
- **上屏预设（`layout.top.preset`）**：
  - `"split"`（默认）：左时钟状态 + 右消息列表
  - `"clock_center"`：居中大时钟 + 底部紧凑状态条/最新消息横幅
- **下屏预设（`layout.bottom.preset`）**：
  - `"default"`：3 仪表卡（CPU/内存/GPU）+ 2 宽卡（网络/系统）
  - `"no_gpu"`：2×2 布局（隐藏 GPU，适合核显/轻薄本）
- **下屏自由组件（`layout.bottom.widgets`）**：
  可指定每个组件的 `type`（`cpu` / `mem` / `gpu` / `net` / `sys`）、`style`（`gauge` 环形 / `bar` 进度条 / `spark` / `list`）与坐标 `x, y, w, h`（逻辑画布 `1024×768`，内容安全区 `x: 40..984, y: 98..674`）。

---

## 4. 上传与更新到社区仓库

1. Fork 本仓库，在 `themes/<你的主题id>/` 放入 `theme.json` 及所需资源（单主题包不超过 5 MB）。
2. 运行校验并更新索引：
   ```sh
   python3 tools/validate_theme.py themes --build-registry
   ```
3. 提交 Pull Request；GitHub Actions 会自动校验 `theme.json` 与资源完整性。
4. **后续更新主题**：修改 `themes/<你的主题id>/` 下的文件并递增 `version`（例如 `1.0.0` → `1.0.1`），再次提交 PR 即可。
