# Aseprite 私有分支改造记录（MODDING NOTES）

> **本文件是"实时台账"**。每次改动官方文件，必须在 §2 表格里加一行。
> upstream 更新后先读 §2 → 逐条核对 → 再 rebase。

- 分支：`mods/main`（工作分支），`main`（跟随 upstream，只做 fast-forward）
- upstream：`https://github.com/aseprite/aseprite.git`
- 最后同步的 upstream commit：`375989a61`（Fix crash using Export Sprite Sheet from a sprite w/selection）
- 最后同步日期：2026-09-10（合并 38 个提交，**零冲突**，见 §18）
- 最后更新本文档：2026-07-27

---

## 1. 目标功能

| # | 功能 | 状态 |
|---|---|---|
| F1 | PSD 原生支持（导入修复 + **导出实现**） | 进行中 |
| F2 | 时间轴每个图层行前显示该图层缩略图 | 进行中 |
| F3 | Ctrl+单击缩略图 → 选中该图层内容边界为选区 | 进行中 |

**F1 帧策略（已定）**：只导出**当前帧**。Aseprite 图层结构 → PSD 图层/图层组一一映射，不做"帧转图层组"。

---

## 2. 需要改动的官方文件（接缝台账）★核心★

改动原则：官方文件里只留 **`#ifdef ENABLE_MODS` 包裹的最小调用**，逻辑全在 `src/app/mods/` 里。

| # | 官方文件 | 改动内容 | 冲突风险 | 状态 |
|---|---|---|---|---|
| S1 | [CMakeLists.txt](../CMakeLists.txt) `:95` | `ENABLE_PSD` 默认 `off`→`on`；新增 `ENABLE_MODS` option | 低 | ✅ |
| S2 | [src/app/CMakeLists.txt](../src/app/CMakeLists.txt) `:158` | 加入 `mods/` 源文件 + `-DENABLE_MODS` | 低 | ✅ |
| S3 | [src/app/file/psd_format.cpp](../src/app/file/psd_format.cpp) | flags 加 SAVE/LAYERS/RGB/RGBA/GRAY/GRAYA/INDEXED；`onSave` 转调 `mods::encode_psd()`，见 §30 | 低 | ✅ |
| S4 | [src/app/ui/timeline/timeline.cpp](../src/app/ui/timeline/timeline.cpp) | **重灾区**，见 §3 逐点清单 | **高** | ✅ |
| S5 | [src/app/commands/commands_list.h](../src/app/commands/commands_list.h) | 注册 `SelectLayerBounds` 命令（可选，供 Lua 调用） | 低 | ☐ |
| S6 | [data/gui.xml](../data/gui.xml) | 菜单项 + 快捷键（可选） | 中 | ☐ |
| S7 | [data/strings/en.ini](../data/strings/en.ini) | 新增字符串 key | 低 | ☐ |
| S8 | [src/CMakeLists.txt](../src/CMakeLists.txt) `:155` | 把 `README.md`/`AUTHORS.md`/`EULA.txt`/`docs/LICENSES.md` 的复制改成 `if(EXISTS)` 可选（本仓库删掉了其中几个，原代码会 configure 报错） | 中 | ✅ |
| S9 | [src/app/file/psd_format.cpp](../src/app/file/psd_format.cpp) | PSD bug 修复 B/C/D，见 §12 | 中 | ✅ |
| **S10** | **[src/psd/decoder.cpp](../src/psd/decoder.cpp)** | PSD bug 修复 A，见 §12。submodule 已 fork 至 `Mornia-source/psd`，见 §28 | 中 | ✅ |
| S11 | [theme.xml](../data/extensions/aseprite-theme/theme.xml) + [dark/theme.xml](../data/extensions/aseprite-theme/dark/theme.xml) | `<fonts>` 块换成 Zfull-GB 像素字体（照搬官方发行版），见 §13 | 中 | ✅ |
| S12 | [timeline.cpp](../src/app/ui/timeline/timeline.cpp) | 表头缩略图开关按钮 `PART_HEADER_THUMBNAILS`，见 §3 的 P9~P12 | 高 | ✅ |
| S13 | [data/strings/](../data/strings/) | 提交官方发布的 23 种语言（`ENABLE_I18N_STRINGS` 保持官方默认 off），见 §15 | 低 | ✅ |
| **S14** | [src/app/CMakeLists.txt](../src/app/CMakeLists.txt) | 给 `dio-lib` 补 `-DENABLE_PSD`，修上游缺陷，见 §18.3 | 中 | ✅ |
| S15 | [src/app/ui/context_bar.cpp](../src/app/ui/context_bar.cpp) | 画笔/轮廓等工具的不透明度（3 处接缝），见 §19 | 中 | ✅ |
| S16 | [color_bar.h](../src/app/ui/color_bar.h) + [color_bar.cpp](../src/app/ui/color_bar.cpp) | 把调色板色条插到调色板上方，见 §20 | 中 | ✅ |
| S17 | [commands_list.h](../src/app/commands/commands_list.h) | 注册 `ShowPaletteBars` 命令 | 低 | ✅ |
| S18 | [data/gui.xml](../data/gui.xml) + [en.ini](../data/strings/en.ini) + [zh_Hans.ini](../data/strings/zh_Hans.ini) | 视图菜单项 + 字符串 | 中 | ✅ |
| S19 | [skin_theme.cpp](../src/app/ui/skin/skin_theme.cpp) | 萨卡兹语的字体替换（2 处接缝），见 §22 | 中 | ✅ |
| S20 | [main_window.cpp](../src/app/ui/main_window.cpp) | 语言变化时重载主题（字体热切换），见 §23 | 中 | ✅ |
| S21 | [xml_translator.h/.cpp](../src/app/i18n/xml_translator.cpp) + [widget_loader.cpp](../src/app/widget_loader.cpp) + main_window.cpp | **界面文本实时重译**，见 §23 | 高 | ✅ |
| S22 | [CMakeLists.txt](../CMakeLists.txt) + [src/ver/CMakeLists.txt](../src/ver/CMakeLists.txt) + [src/ver/info.c](../src/ver/info.c) | `MODS_UPDATE_URL`：更新检查指向自建服务器，见 §24 | 低 | ✅ |
| S23 | [data/gui.xml](../data/gui.xml) | 帮助菜单只保留「关于」，见 §26 | 中 | ✅ |
| S24 | [about.xml](../data/widgets/about.xml) + en.ini + zh_Hans.ini | 「关于」增加本构建的说明与声明，见 §26 | 中 | ✅ |
| S25 | [CMakeLists.txt](../CMakeLists.txt) + [src/app/CMakeLists.txt](../src/app/CMakeLists.txt) + [src/app/app.cpp](../src/app/app.cpp) | `MODS_TITLE_SUFFIX`：标题栏后缀，见 §26.3 | 低 | ✅ |
| S39 | [src/app/CMakeLists.txt](../src/app/CMakeLists.txt) + [transformation.h](../src/app/transformation.h) + [transformation.cpp](../src/app/transformation.cpp) | 自由变换网格、透视与采样边界，见 §40.1 | 低 | ✅ |
| S40 | [src/app/ui/editor/](../src/app/ui/editor/) | 自由变换分割的单击/拖动、手柄及预览接入，见 §40.1 | 中 | ✅ |

### 我们自己的文件（无冲突风险，续）

| 文件 | 作用 |
|---|---|
| [run.cmd](../run.cmd) | **一键 configure+编译+启动**，见 §7.5 |
| [package.cmd](../package.cmd) | **打包成可移植 zip**，见 §21 |
| [data/mods/icons/layer_thumbnails.png](../data/mods/icons/layer_thumbnails.png) | 缩略图开关图标（24×12，两帧，黑色蒙版） |

### 我们自己的文件（无冲突风险）

| 文件 | 作用 |
|---|---|
| [src/app/mods/ui/layer_thumbnail.h](../src/app/mods/ui/layer_thumbnail.h) | F2 接口 |
| [src/app/mods/ui/layer_thumbnail.cpp](../src/app/mods/ui/layer_thumbnail.cpp) | F2 实现 + LRU 缓存 |

---

## 3. timeline.cpp 接缝逐点清单（S4 展开）

新增 `PART_ROW_THUMBNAIL`，插入在 **eye 图标之前**（即最左列）。
以下行号基于 upstream `35c35e645`，rebase 后需重新定位。

**统一手法**：在 include 区定义宏，官方代码里只出现 `MODS_THUMB_W()` 一个 token：

```cpp
#ifdef ENABLE_MODS
  #include "app/mods/ui/layer_thumbnail.h"
  #define MODS_THUMB_W() (mods::layer_thumbnail_width(headerBoxWidth()))
#else
  #define MODS_THUMB_W() 0
#endif
```
关掉 `ENABLE_MODS` 时展开为 `0`，列布局与官方**逐像素一致**。

| 点 | 位置 | 要做什么 | 状态 |
|---|---|---|---|
| P0 | include 区（`app/thumbnails.h` 之后） | 上面的宏定义 | ✅ |
| P1 | `enum` 中 `PART_ROW` 之后 | 加 `PART_ROW_THUMBNAIL` | ✅ |
| P2a | `getPartBounds()` `PART_HEADER_EYE/PADLOCK/CONTINUOUS/GEAR/ONIONSKIN/LAYER` | x 全部 `+ MODS_THUMB_W()`（**否则表头开关与图层列错位**） | ✅ |
| P2b | `getPartBounds()` `PART_ROW_*` | 新增 `case PART_ROW_THUMBNAIL`（x=`bounds.x`, w=`MODS_THUMB_W()`）；EYE/PADLOCK/CONTINUOUS/TEXT 的 x 全部 `+ MODS_THUMB_W()` | ✅ |
| P3 | `hitTest()` | 在 EYE 判断**之前**加 THUMBNAIL 命中判断 | ✅ |
| P4 | `drawLayer()` 画 eye 之前 | `drawPart(timelineLayer())` 画底 + `mods::draw_layer_thumbnail(...)` | ✅ |
| P5 | `onMouseDown` / `kMouseUp` 右键菜单 / `kDoubleClick` | `case PART_ROW_THUMBNAIL:` fallthrough 到 `PART_ROW_TEXT`（→ 白送 Ctrl+单击选边界、右键图层菜单、双击图层属性） | ✅ |
| P6 | `onDrag()` switch | 加入 fallthrough 列表 | ✅ |
| P7 | `updateStatusBar()` | 加提示文本（说明 Ctrl/Shift/Alt 组合） | ✅ |
| P8 | `setFrame()` 内 `invalidateFrame` 之后 | **换帧要让缩略图列失效**（`invalidateFrame` 只覆盖 cel 列） | ✅ |
| P9 | `enum` 中 `PART_HEADER_GEAR` 之前 | 加 `PART_HEADER_THUMBNAILS`（开关按钮） | ✅ |
| P10 | `getPartBounds()` 表头 | 新增 `case PART_HEADER_THUMBNAILS`（x=`3*hbw`, w=`MODS_HDR_W()`） | ✅ |
| P11 | `hitTest()` 表头链 | 在 GEAR **之前**判断（gear 现在右移了一格） | ✅ |
| P12 | `drawHeader()` / `onMouseDown` / `updateStatusBar()` | 绘制按钮 + 点击切换（`layout()`+`invalidate()`）+ 状态栏提示 | ✅ |

**两个宽度宏的区别（重要）**：
```cpp
#define MODS_THUMB_W() (mods::layer_thumbnail_width(headerBoxWidth()))  // 关闭时 = 0，列收起
#define MODS_HDR_W()   (headerBoxWidth())                              // 恒定，否则关掉后按钮消失、无法再开
```
表头 gear/onionskin/layer 用 `MODS_HDR_W()`；图层行的 text 用 `MODS_THUMB_W()`。
关闭时表头会比图层行多一格，视觉上有轻微错位，但保证按钮永远可点。

> ⚠️ **P2a/P2b 是最容易被 upstream 打断的点**。upstream 若调整图层面板列布局，先看这里。
> ⚠️ `invalidateLayer()` 用的是 `PART_ROW`（整行宽 `separatorX()`），已覆盖缩略图列，**无需改**。

### 已知小瑕疵（暂不修）
- 图层面板默认宽度（pref `general.timelineLayerPanelWidth`）没为新列加宽，
  首次启用时图层名会被挤窄一格。拖一下分隔条即可，且会持久化。
  不改的原因：改 pref 默认值只影响全新安装，加"自动加宽"逻辑反而是个易错的有状态接缝。

---

## 4. 关键发现（省了大量工作）

### 4.1 PSD 支持已存在一半 —— 但是一个 2021 年停摆的贡献
- 解析库内置：[src/psd/](../src/psd/)（decoder.cpp / image_resources.cpp），是**独立 submodule**（aseprite/psd 仓库），**不是**第三方依赖
- 导入已实现：[psd_format.cpp:402](../src/app/file/psd_format.cpp:402) `onLoad`，含混合模式映射表
- 导出**完全没写**：[psd_format.cpp:439](../src/app/file/psd_format.cpp:439) 直接 `return false`
- 官方默认关闭：`option(ENABLE_PSD "Enable experimental support for .psd files" off)`

**为什么官方不启用** —— `git log -- src/psd` 说得很清楚：

```
2021-10-18  9a12eb584  Initial to decode PSD files
2021-10-20  7745921a2  Optimize image transparency detection
2021-10-21  6e00c74f5  Add image processing scanline by scanline
2021-11-03  174ec2863  Add support for frame-by-frame animation
2021-12-15  72cf9c12f  Merge branch 'beta-psd' into beta
2025-04-17  d9a138357  Update modules        ← 唯一后续，纯机械维护
```
两个月冲到能读简单 PSD 就停了，之后四年只有 clang-format 和 submodule 版本号更新。
半吊子的导入比没有导入更糟（静默出错 = 支持地狱），所以锁在开关后面标 experimental。

### 4.1.1 ★ZIP 压缩★（已实现，2026-09-10，见 §29）

| 缺口 | 证据 | 后果 |
|---|---|---|
| **ZIP 压缩完全没实现** | [decoder.cpp:1175](../src/psd/decoder.cpp:1175) `case ZIPWithoutPrediction: // TODO break;`（1179 同）| ⚠️ **致命**。Photoshop 对 16/32bit 必用 ZIP，8bit 也常用。命中就 `break` 走掉 —— **静默产出空图层，不报错** |
| CMYK/Lab/Duotone/Multichannel | [decoder.cpp:50-57](../src/psd/decoder.cpp:50) 头部照单全收，但无色彩转换路径 | 颜色错乱 |
| 附加图层信息丢弃 | [decoder.cpp:416](../src/psd/decoder.cpp:416) `// TODO: what to do with the data read in this segment?`（444/445/483/693 同） | 调整图层 / 图层蒙版 / 智能对象 解析完就丢 |
| 自定义通道数 | [decoder.cpp:738](../src/psd/decoder.cpp:738) `throw "Invalid number of channels" // TODO` | 直接抛异常 |

**好消息**：`third_party/zlib` 已在构建里（`ZLIB::ZLIB` → `zlibstatic` 别名，
[third_party/CMakeLists.txt:17](../third_party/CMakeLists.txt:17)），接 inflate 即可，**不用新增依赖**。

### 4.2 F3 的核心逻辑 upstream 已有！
[src/app/util/layer_boundaries.h](../src/app/util/layer_boundaries.h)：
```cpp
enum SelectLayerBoundariesOp { REPLACE, ADD, SUBTRACT, INTERSECT };
void select_layer_boundaries(doc::Layer*, doc::frame_t, SelectLayerBoundariesOp);
```
且 **timeline.cpp:779 已经把 Ctrl+单击图层名 绑定到它**（`is_select_layer_in_canvas_key_pressed`，
macOS 为 Cmd，其他平台 Ctrl；修饰键组合：Alt+Shift=INTERSECT，见 timeline.cpp:166）。

**结论：F3 = 把已有行为接到新的 thumbnail part 上，几行代码。**

### 4.3 缩略图基础设施已有
[src/app/thumbnails.h](../src/app/thumbnails.h)：`thumb::get_cel_thumbnail(display, cel, scaleUpToFit, fitInSize)`
- 已用于 cel 格子内缩略图（timeline.cpp:2593，受 `docPref().thumbnails.enabled()` 控制）
- **无缓存**，每次调用都 `render::Render` 重渲染 → 图层列每帧重绘会卡
- ⇒ 我们在 `mods/` 里加一层 LRU 缓存，key = `(cel->id(), cel->version(), cel->image()->version(), size)`
  （`doc::Object::version()` 见 [src/doc/object.h:27](../src/doc/object.h:27)）

### 4.4 选区 API
`doc::Mask::fromImage(image, origin, alphaThreshold)` — [src/doc/mask.h:78](../src/doc/mask.h:78)
参考用法见 [cmd_mask_content.cpp](../src/app/commands/cmd_mask_content.cpp)

---

## 5. 外部参考资料

### 5.1 PSD 导出参考实现（★F1 的规格书★）
`C:\Users\Cherry\AppData\Roaming\Aseprite\scripts\Export as psd.lua`

- **不是官方脚本**。第三方 MIT 项目：
  - 作者：Mooncake Sugar (Tsukina-7mochi)，v1.3.2
  - 主页：https://github.com/Tsukina-7mochi/aseprite-scripts/blob/master/psd/
  - License：MIT ⇒ 可移植，**须保留署名**
- 这是一份**已验证可用**的 PSD 写入实现，直接当规格书移植成 C++。已踩过的坑：

| 要点 | 脚本位置 | 说明 |
|---|---|---|
| PackBits/RLE 压缩 | L64-141 | 每行独立压缩，奇数长度补 `\x80` |
| 文件头 | L278-287 | `8BPS`, ver=1, 6字节reserved=0, channels=4, H, W, depth=8, colorMode=3 |
| 通道顺序与 ID | L501-504 | R=0, G=1, B=2, **A=0xFFFF** |
| 图层组闭合记录 | L415-447 | 名字为 `</Layer {name} >`，`lsct` data=3（bounding divider） |
| 图层组起始记录 | L543-568 | `lsct` data=1(展开)/2(折叠) |
| 空图层 | L464-486 | bounds 全 0，channel 数据 `\x00`×8，size 全 2 |
| 图层名 | L167-175 | Pascal string，pad 到 4 字节倍数，maxLen 128 |
| 不透明度合成 | L492 | `floor(layer.opacity/255 * cel.opacity)` |
| 混合模式表 | L201-221 | Aseprite BlendMode → PSD 4字符码（**导出方向，与 psd_format.cpp 的表互为反向**）|
| 合成图像段 | L620-712 | 删掉隐藏图层 → flatten → 全画布 RLE（画布外补 0）|
| Layer&Mask 段长度 | L599-615 | 奇数需补 1 字节 |

### 5.2 PSD 导入参考
`C:\Users\Cherry\AppData\Roaming\Aseprite\scripts\import from psd.lua`
- 配套脚本（非官方，基于上面那个写的），只支持 depth=8 / colorMode=3
- 有用的点：`lsct` 解析（L425-449）、UTF-16BE→UTF-8 图层名转换（L16-43）、`unpackBits`（L191）
- 优先级低 —— 我们的 C++ decoder 已比它完整

---

## 6. 插件（Lua）兼容性守则

硬性要求：**不能破坏原有插件支持**。

- ✅ 只**新增** Lua API/命令，绝不修改已有签名
- ✅ 新命令走标准 `Command` 注册，插件可 `app.command.SelectLayerBounds()`
- ⚠️ 新增快捷键前检查是否与常用插件冲突
- ⚠️ 改 `data/gui.xml` 时只加节点，不动已有 id
- 🔁 每次改完跑 `tests/` 回归

---

## 7. 构建（本机已验证的完整配方）

### 7.1 本机环境（2026-07-27 实测）

| 项 | 值 |
|---|---|
| MSVC | 14.44.35207，**VS2022 Build Tools**（非 Community）<br>`C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools` |
| Windows SDK | 10.0.26100.0 |
| cmake | `C:\Program Files\CMake\bin\cmake.exe` |
| ninja | `C:\Users\Cherry\AppData\Local\Programs\Python\Python310\Scripts\ninja.exe` |
| Skia | `m124-08a5439a6b`（版本号取自 [laf/misc/skia-tag.txt](../laf/misc/skia-tag.txt)） |
| Skia 位置 | `C:\Users\Cherry\deps\skia` |
| submodules | 已全部 checkout，**无需** `git submodule update --init` |

### 7.2 Skia 依赖

预编译包，**不需要** depot_tools 从源码编译。仅 27.4 MB：
```
https://github.com/aseprite/skia/releases/download/m124-08a5439a6b/Skia-Windows-Release-x64.zip
```
URL 生成规则见 [laf/misc/skia-url.sh](../laf/misc/skia-url.sh)（版本号从 `skia-tag.txt` 读）。
GitHub **直连可用**，本机代理（混合端口 10808）备用但实测未用上。
解压后须有 `out/Release-x64/skia.lib`（约 29 MB）。

### 7.3 配置 + 编译

必须先起 MSVC 环境，所以落盘成两个脚本（都在仓库根，已加进 .gitignore 待办）：

`_configure.cmd`：
```bat
@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "C:\Users\Cherry\Documents\My Games\Terraria\tModLoader\ModSources\aseprite"
cmake -B build -G Ninja ^
  -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
  -DLAF_BACKEND=skia ^
  -DSKIA_DIR=C:/Users/Cherry/deps/skia ^
  -DSKIA_LIBRARY_DIR=C:/Users/Cherry/deps/skia/out/Release-x64 ^
  -DSKIA_LIBRARY=C:/Users/Cherry/deps/skia/out/Release-x64/skia.lib ^
  -DENABLE_PSD=ON ^
  -DENABLE_MODS=ON
```

`_build.cmd`：
```bat
@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "C:\Users\Cherry\Documents\My Games\Terraria\tModLoader\ModSources\aseprite"
ninja -C build aseprite
```

### 7.5 一键脚本 [run.cmd](../run.cmd) ★日常就用这个★

```
run.cmd                 configure(按需) + 编译 + 启动
run.cmd <文件>          同上，并打开指定文件
run.cmd --build         只编译，不启动
run.cmd --reconfigure   强制重新 configure（**新增 data/ 文件后必须用**）
run.cmd --clean         删掉 build\ 从头来
```

脚本内置的几个要点（都是踩过坑才加的）：
- 自动加载 vcvars64（已有 `cl.exe` 则跳过）
- **编译前自动关闭正在运行的 aseprite.exe** —— 否则链接器报
  `LNK1104: 无法打开文件 bin\aseprite.exe`
- Skia / vcvars 缺失时给出明确错误而不是一堆看不懂的输出
- 用 `set "BUILDRC=%ERRORLEVEL%"` 显式取 ninja 退出码
  （`if errorlevel 1` 在此处不可靠，实测编译失败仍会走到成功分支）
- ⚠️ **批处理陷阱**：`echo %VCVARS%` 在 `if (...)` 块内会因路径含 `(x86)` 的
  右括号提前闭合代码块，报 `\Microsoft was unexpected at this time.`
  → 必须用延迟展开 `!VCVARS!`

### 7.4 踩过的坑

- **首次 configure 要 ~707 秒**（大量 libarchive/curl 的 try_compile 探测）。
  之后有缓存，重跑 configure+generate 只要 ~13 秒。
- **generate 阶段会因缺文件失败**：`EULA.txt` / `README.md` / `docs/LICENSES.md`
  在本工作区被删了，而 [src/CMakeLists.txt](../src/CMakeLists.txt) 硬引用它们。
  已用接缝 S8（`if(EXISTS)` 守卫）解决。`INSTALL.md` **不**影响构建。

---

## 8. upstream 同步流程

```
git fetch upstream
git checkout main && git merge --ff-only upstream/main
git checkout mods/main && git rebase main
```
冲突时按 §2/§3 台账逐条核对。重点看 P2。

---

## 9. 变更日志

| 日期 | 内容 |
|---|---|
| 2026-07-27 | 建立本文档；完成现状盘点（§4）；确定 F1 帧策略=当前帧 |
| 2026-07-27 | 完成 S1/S2 骨架（`ENABLE_MODS` 开关 + `src/app/mods/`） |
| 2026-07-27 | 完成 **F2 + F3**：S4 全部 9 个接缝点 + `mods/ui/layer_thumbnail.*` |
| 2026-07-27 | 加接缝 S8（CMake 可选 data 文件）；`.gitignore` 加 `_configure.cmd`/`_build.cmd` |
| 2026-07-27 | ✅ **编译通过**（1566/1566，0 error），`aseprite.exe` 21.7 MB |
| 2026-07-27 | ✅ **F2/F3 GUI 实测全部通过**，见 §11 |
| 2026-07-27 | 缩略图列位置改为「链接列之后、图层名之前」（原在最左）。表头 eye/padlock/continuous 恢复官方位置，只有 gear/onionskin/layer 右移 → **接缝更小** |
| 2026-07-27 | ✅ **修复 PSD 打开闪退 + 中文图层名乱码**（同一根因），见 §12 |
| 2026-07-27 | ✅ **中文像素字体**：照搬官方发行版的 Zfull-GB.ttf 方案（接缝 S11），见 §13 |
| 2026-07-27 | ✅ **表头缩略图开关按钮**（接缝 S12，P9~P12）。图标走运行时着色的自有 PNG，不动 sheet.png / theme.xml 的图标部分 |
| 2026-07-27 | ✅ **字体回退链**（S11 续，§13.5）；实测中/俄/韩/阿 4 种文字全部像素渲染、同基线 |
| 2026-07-27 | ✅ **多语言支持**（S13）：`ENABLE_I18N_STRINGS=ON`，得到 44 种语言，见 §15 |
| 2026-07-27 | ✅ **PSD 图层可见性**修复，见 §12.7 |
| 2026-07-27 | ✅ **一键脚本 run.cmd**，见 §7.5 |
| 2026-07-27 | ✅ **代码冗余审查**，见 §16 |
| 2026-07-27 | ❌ 确认 **PSD 图层蒙版尚未支持**，方案已记录，见 §12.8 |

---

## 12. PSD 打开闪退 + 中文乱码：根因与修复（2026-07-27）

### 12.1 复现样本
`C:\Users\Cherry\Downloads\信仰搅拌机-泰拉小人.psd`（89,994 字节）
- 8bit / RGB / 268×80 / 22 图层 / 无图层组
- 压缩：Raw 54 通道 + RLE 34 通道（**不含 ZIP**，所以与 §4.1.1 无关）
- layer count 字段为 **负数 -22**（PSD 规范：负数表示首个 alpha 通道存合并结果透明度）
  → decoder 已正确处理（[decoder.cpp:763](../src/psd/decoder.cpp:763)），**不是** bug
- 22 个图层全部带 `luni`（Unicode 名）附加信息块

### 12.2 定位过程（可复用的方法）
| 步骤 | 结论 |
|---|---|
| `-b file.psd --save-as out.png` | ✅ 成功 → **解码器没问题，是 GUI 路径** |
| `--verbose` 日志 | 崩在 `APP: Finish launching...` 之后 → UI 构建/首绘阶段 |
| 退出码 `0xC000001D` | STATUS_ILLEGAL_INSTRUCTION = MSVC `std::terminate` 的 `ud2` → **未捕获异常** |
| A/B 测试：`[Mods] LayerThumbnails=0` | ❌ 仍崩 → **与我们的缩略图代码无关** |
| 清 doc-pref ini / 换文件名 | ❌ 仍崩 → 与配置无关 |
| **把图层名原地改成 ASCII（长度不变）** | ✅ **不崩** → **根因 = 图层名编码** |

> 💡 **方法论**：批处理 vs GUI 的差异是绝佳的二分线 —— 批处理不渲染文字。
> 「原地改字节、保持长度」是定位编码类崩溃的高效手段。

### 12.3 根因
PSD 把图层名存**两份**：
1. 传统 Pascal 字符串 —— **系统代码页**（本例 GBK），无法可靠推断
2. `luni` 附加块 —— UTF-16BE 真正的 Unicode 名

upstream 在 [decoder.cpp:592](../src/psd/decoder.cpp:592) **解析了 `luni` 但只打了个 TRACE 就丢掉**，
于是图层名用了 GBK 字节。后果**两个**：
- 显示成乱码（`ͼ�� 3` 而不是 `图层 3`）
- GBK 字节**不是合法 UTF-8**，喂给 Skia/HarfBuzz 文字排版 → 抛异常 → 未捕获 → **闪退**

### 12.4 四处修复
| # | 文件 | 修复 |
|---|---|---|
| **A** | [src/psd/decoder.cpp](../src/psd/decoder.cpp) | 新增自包含 `mods_wide_to_utf8()`（含 UTF-16 代理对处理），把 `luni` 结果赋给 `layerRecord.name`。⚠️ submodule |
| **B** | [psd_format.cpp](../src/app/file/psd_format.cpp) | 新增 `psd_sanitize_utf8()`，非法 UTF-8 字节替换为 `?`。**这是止住闪退的兜底**，覆盖无 `luni` 的老 PSD（Photoshop 6 之前） |
| **C** | [psd_format.cpp](../src/app/file/psd_format.cpp) | `ImageSpec(..., header.width, header.width)` → `header.height`。upstream 笔误，非方形 PSD 画布高度全错（本例 268×80 被读成 268×268） |
| **D** | [psd_format.cpp](../src/app/file/psd_format.cpp) | 重名图层分支 `cel(frame_t(0))->imageRef()` 未查空指针，改为 `else if (Cel* cel = ...)` |

### 12.5 验证结果
| 项 | 修复前 | 修复后 |
|---|---|---|
| GUI 打开 | 闪退 `0xC000001D` | ✅ 正常 |
| 画布尺寸 | 268×268 | ✅ 268×80 |
| 图层名 | `ͼ�� 3` | ✅ `图层 3`，字节核验 `E5 9B BE E5 B1 82 ...` 逐字正确 |

> ⚠️ 探测脚本用 Lua `%q` 打印会把 `0x9D` 之类字节转义成 `\157`，看起来像乱码但其实是**打印假象**。
> 核验编码要 dump 十六进制。

### 12.6 图层组导入错乱（已修，2026-09-10）

**现象**：打开带图层组的 PSD，多出 `Layer 1` / `Group` / `Frame 1` 三个虚假图层，
且组是空的、真实图层全被摊到顶层。

**取证**：直接解析 PSD 的 layer records，看到真实结构是
```
[0] </Layer Frame 1 >  lsct=3   ← 分隔符
[1..3] RedBox/GreenBar/BlueDot
[4] </Layer AGroup >   lsct=3
[5] InGroup
[6] AGroup             lsct=1   ← 展开的组
[7] Frame 1            lsct=2   ← 折叠的组
```

**两个独立缺陷**：

**(a) `isCloseGroup()` 漏了折叠的组**（[psd.h](../src/psd/psd.h)，submodule）
```cpp
bool isCloseGroup() const { return sectionType == SectionType::OpenFolder; }  // 只认 lsct=1
```
枚举是 `Others=0, OpenFolder=1, CloseFolder=2, BoundingSection=3`。
PSD 里 **1=展开的组、2=折叠的组，两者都是组的头记录**。
lsct=2 掉进"普通图层"分支 → 变成假图层，且它本该关闭的组永远拿不到名字。

> 📌 记录顺序是**自下而上**的：组先出现分隔符(3)、内容、最后是带名字的
> 折叠/展开记录。按文件顺序读时，分隔符是组的**开始**、折叠记录是**结束** ——
> 所以 `isOpenGroup`/`isCloseGroup` 的命名看着是反的，其实逻辑没错。

**(b) ★`onBeginImage` 把当前组打回根★**（[psd_format.cpp](../src/app/file/psd_format.cpp)）
```cpp
if (m_layers.empty()) {          // m_layers 只统计"图像层"
  m_layerGroup = m_sprite->root();   // ← 破坏性副作用
  createNewLayer("Layer 1");
}
```
本意是"PSD 完全没有图层记录时造一个层"。但当**文件第一条记录是组分隔符**时：
组刚建好、`m_layers` 仍为空 → 既造出假的 `Layer 1`，又把 `m_layerGroup` 重置成根，
**后续所有图层都跑到了顶层**。
→ 改用 `m_sawLayerRecords`（在 `onBeginLayer` 里对**任何**记录置位）判断。

**修复后**：结构与 PSD 内容一一对应，真实 PS 文件无回归。

### 12.6.1 顺带发现（未修）
`onLayersAndMask` 按**索引**把 `layersInfo.layers[i]` 对应到 `m_layers[i]`，
但前者含组记录、后者只有图像层。有组时两者数量不等，
被 `layersInfo.layers.size() == m_layers.size()` 整块跳过
→ **有图层组的 PSD，混合模式和 cel 位置根本没被应用**。

### 12.7 图层可见性丢失（已修）

**问题**：PSD 的图层隐藏状态导入后全丢，所有图层都是显示。

**原因**：[psd_format.cpp](../src/app/file/psd_format.cpp) 的 `onBeginLayer` 里
有一行被**注释掉**的 `// m_currentLayer->setVisible(layerRecord.isVisible());`
—— 未完成的功能，不是死代码。

**为什么当初被注释掉**（不能简单地取消注释）：
`onEndLayer` 里有 PSD 逐帧动画的支持分支。对动画 PSD，图层的"隐藏"位表示
**"该图层不在这一帧出现"**，那个分支已经把它表达成 cel 的有无了。
若同时 `setVisible(false)`，整个图层会消失，动画就没了。

**正确改法**：只在**未走动画分支**时应用可见性：
```cpp
const bool usesFrameAnimation = (!m_framesInfo.empty() &&
                                 layerRecord.inFrames.size() == m_framesInfo.size());
if (m_currentLayer && !usesFrameAnimation)
  m_currentLayer->setVisible(layerRecord.isVisible());
```
图层组同样带这个标志位，`isCloseGroup()` 分支里也补上了 `setVisible()`。

**验证**（`信仰搅拌机-泰拉小人.psd`）：18 显示 / 4 隐藏，
与 Python 解析出的 flags 位（`图层 3`/`图层 2`/`图层 7`/`图层 9` 的 bit1=1）**完全一致**。

### 12.8 图层蒙版（已实现，2026-09-10，见 §31）

明确回答：**没有做兼容**。现状：
- [decoder.cpp:931](../src/psd/decoder.cpp:931) 直接**跳过**每图层的蒙版数据段：
  ```cpp
  uint32_t maskLength = read32();
  m_file->seek(m_file->tell() + maskLength);   // 蒙版参数全丢
  ```
- 蒙版**像素**在通道数据里（`ChannelID::UserSuppliedMask = -2`、
  `RealUserSuppliedMask = -3`，[psd.h:233](../src/psd/psd.h:233)），
  decoder 会把这些通道 ID 塞进 `img.channels`，但
  [psd_format.cpp](../src/app/file/psd_format.cpp) 的通道分发只认
  Red/Green/Blue/Alpha/TransparencyMask，`-2`/`-3` 落到 if/else 链末尾被静默丢弃
- 只有**全局**蒙版信息被解析（`readGlobalMaskInfo`），那是另一回事

**实现方案（待做）**：Aseprite 没有"图层蒙版"这个概念，所以只能**烘进 alpha**：
1. decoder 里读出蒙版矩形（top/left/bottom/right）+ 默认色 + 参数，加进 `LayerRecord`
2. 分发 `-2` 通道的像素数据给 delegate
3. psd_format 里把蒙版值乘进图层 alpha（注意蒙版矩形与图层矩形**不一定重合**，
   矩形外用蒙版的默认色填充）

工作量与 encoder 相当，且同样落在 submodule 里。

---

## 13. 中文像素字体：官方同款方案（已解决）

### 13.1 走过的弯路（记下来免得重犯）
我一开始把中文显示问题归因为 `fonts.xml` 的回退链配置。**这是错的**：
`data/fonts/fonts.xml` 与官方安装版**逐字节相同**（仅 CRLF/LF 差异），官方也没装中文语言包。
用户直接指出"官方发行版显示汉字没问题"——是对的，配置不是原因。

### 13.2 真正的答案：官方发行版换掉了整个默认字体
官方安装目录里藏着一个 **6 MB 的字体文件**：
```
C:\Program Files\Aseprite\data\extensions\aseprite-theme\Zfull-GB.ttf
C:\Program Files\Aseprite\data\extensions\aseprite-theme\dark\Zfull-GB.ttf
```
`Zfull-GB` = **Zpix（最像素）的简体 GB 全字集版**，一个真正的点阵/像素 TrueType 字体，覆盖 CJK。

官方发行版的 `theme.xml` 把默认字体整体换成了它：
```xml
<fonts>
    <font name="Zfull-GB" type="truetype" antialias="false" file="./Zfull-GB.ttf"></font>
    <font id="default" font="Zfull-GB" size="10"/>
    <font id="mini"    font="Zfull-GB" size="10"/>
</fonts>
```
关键点：
- **`antialias="false"`** —— theme.xml 支持这个属性，保证像素感
- default 和 mini **同一字体同一字号 10**，所以拉丁字符和汉字字号、基线完全一致
- **git 仓库里没有这个 ttf**，仓库的 theme.xml 仍用点阵 `aseprite_font.png`（无 CJK 字形）
  → 这就是"仓库自建版"和"官方发行版"的差异所在

官方 `data/strings/` 里有 `zh_Hans.ini`，中文是官方支持语言，字体是为它配套塞进去的。

### 13.3 我们的做法（接缝 S11）
1. 从官方安装目录复制 `Zfull-GB.ttf` 到 `data/extensions/aseprite-theme/` 和 `dark/`
   （md5 `55f2c9a22f5d166731c35e706edea600`，两处同一文件）
2. 两个 `theme.xml` 的 `<fonts>` 块照抄官方

> 📌 `data/` 的复制是 `file(GLOB_RECURSE)`（[src/CMakeLists.txt:134](../src/CMakeLists.txt:134)），
> **glob 在 configure 时求值** —— 新增 data 文件后必须重跑 configure，否则不会被复制到 `bin/data/`。
> 不需要为此加接缝。

> ⚖️ 许可：Zpix 字体文件与官方发行版完全一致。自用构建无问题；若要分发需确认 Zpix 授权条款。

### 13.4 修复前后
| | 修复前 | 修复后 |
|---|---|---|
| 汉字 | 回退到 14px 系统矢量字，比行高还大、上下裁切、抗锯齿 | ✅ 像素字体，与数字同字号同基线 |
| 拉丁字符 | 点阵 `aseprite_font.png` | 同一 Zfull-GB，观感一致 |

### 13.5 ★为什么没下载额外字体，其他语言也能像素显示★

这一节推翻了我最初两次错误的解释，最终结论经过实测。

**第一步：Zfull-GB 到底覆盖哪些文字**（直接解析 TTF 的 cmap 表，22973 个码位）

| Unicode 区块 | 覆盖率 |
|---|---|
| CJK 统一汉字 | **99.6%** (20910/20992) |
| 假名 | 92.2% |
| 拉丁（基本+扩展） | 60.0% |
| 希腊 | 50.7% |
| 西里尔 | 36.7% |
| **谚文音节** | **0%** (0/11172) |
| **阿拉伯 / 泰文 / 希伯来 / 天城文** | **0%** |

所以中/俄/希腊/日假名是**字体自带的真像素字形**；
而韩语、阿拉伯语**字体里一个字形都没有**。

**第二步：那谚文是谁画的？**
- ❌ 不是我加的 `<fallback>` —— **实测把回退整块删掉，韩语显示完全不变**
- ✅ 是 **Skia 排版器的逐字符自动字体替换**：
  [laf/text/skia_text_blob_shaper.cpp:135](../laf/text/skia_text_blob_shaper.cpp:135)
  ```cpp
  auto fontRun = SkShaper::MakeFontMgrRunIterator(text.c_str(), text.size(),
                                                  skFont, skFontMgr,
                                                  "Arial",  // Fallback
                                                  ...);
  ```
  主字体缺字形时，Skia 通过 `SkFontMgr`（Windows 后端 = DirectWrite）
  向系统要一个有该字形的字体 —— 用的是**操作系统预装字体**
  （韩语→Malgun Gothic，阿拉伯语→Segoe UI 等），所以**不需要下载任何东西**。

**第三步：为什么替补的矢量字看起来也是像素风、还同基线**
- 替补字体沿用同一个 `SkFont` 尺寸 → **字号一致、基线一致**
- 渲染沿用我们设的 **`antialias="false"`** → 无抗锯齿、硬边缘
- 再叠加 `screen_scale=2` 的最近邻整数放大 → 更显块状

⇒ **`<fallback>` 元素是多余的，已删除**（符合去冗余原则）。

### 13.6 顺带记录：两个 antialias 默认值不一致（upstream 的坑）
| 分支 | `antialias` 默认 |
|---|---|
| `type="truetype"`（[skin_theme.cpp:257](../src/app/ui/skin/skin_theme.cpp:257)） | **true** |
| `system="字体名"`（[skin_theme.cpp:192](../src/app/ui/skin/skin_theme.cpp:192)） | **false** |

同一个属性名，两个分支默认值相反。用 `system=` 时想开抗锯齿必须显式写 `antialias="true"`。

另外 `theme.xml` 的 `<font>` **确实**支持 `<fallback size="N">` 子元素
（[skin_theme.cpp:346](../src/app/ui/skin/skin_theme.cpp:346)，`size` 生效于
[font_data.cpp:92](../src/app/fonts/font_data.cpp:92)）—— 只是本例用不上。
若将来需要**指定**替补字体（而非交给系统挑），这就是入口，且 `size` 必须与主字体一致。

### 13.7 实测结果（4 种文字，全部像素渲染、同字号同基线）
| 语言 | 字形来源 | 结果 |
|---|---|---|
| 简体中文 `zh_Hans` | Zfull-GB 自带 | ✅ `文件(F) 编辑(E) 精灵(S) 图层(L) 帧(R) 选择(T)` |
| 俄语 `ru` | Zfull-GB 自带 | ✅ `Файл(F) Редактировать(E) Спрайт(S)` |
| 韩语 `ko` | **系统字体替换** | ✅ `파일 편집 스프라이트 레이어 프레임` |
| 阿拉伯语 `ar` | **系统字体替换** | ✅ `مساعدة عرض تحدو الإطار الطبقة` |

---

## 15. 多语言支持（接缝 S13）

**问题**：我们的构建没有语言可选。
`data/strings/` 仓库里**只有 `en.ini`**（官方发行版有 24 个），
而 `Strings::availableLanguages()`（[strings.cpp:52](../src/app/i18n/strings.cpp:52)）
扫描 `data/strings/` 和 `data/strings.git/` 里的 `*.ini` —— 只有一个文件，选择器自然是空的。

**做法**：打开官方机制 `ENABLE_I18N_STRINGS=ON`。它用 CMake FetchContent
克隆 `https://github.com/aseprite/strings.git` 到 `bin/data/strings.git`
（[src/CMakeLists.txt:111](../src/CMakeLists.txt:111)）。

选它而不是从官方安装目录复制 24 个 ini 的理由：**这是官方机制且自动跟随上游**，
符合硬性要求 1；复制快照会过时。

**结果**：拿到 **44 种语言**（比官方发行版的 24 个还多，因为直接克隆了上游最新仓库）。
切换入口：`编辑 > 偏好设置 > 常规 > Language`，或直接改
`%APPDATA%\Aseprite\aseprite.ini` 的 `[general] language=`。

> ⚠️ configure 时需要网络（克隆 strings 仓库）。离线环境要退回 `-DENABLE_I18N_STRINGS=OFF`。

---

## 16. 代码冗余审查（2026-07-27）

对本分支所有改动做了一遍自查，发现并处理：

| 发现 | 处理 |
|---|---|
| `clear_layer_thumbnail_cache()` 已定义但**从未被调用**（死代码） | 接到 `Timeline::onInitTheme()` 上。缓存的 surface 绑定显示色彩空间、图标用主题色着色，主题切换本就该丢弃缓存 —— 这个函数是有用的，不该删 |
| `decoder.cpp` 里我加的 `#include <string>` 与 `psd.h` 重复 | 删除 |
| `draw_layer_thumbnails_toggle()` 里构造 `gfx::Rect src` 只为取 4 个分量 | 改成直接用 `srcx` 整数 |
| `psd_format.cpp` 那行被注释掉的 `// setVisible(...)` | 不是死代码而是**未完成功能**，已正确实现（见 §12.7） |
| theme.xml 里我加的 `<fallback>` 块 | **实测证明无效果**（删掉后韩语显示不变），Skia 已自带自动替换 → 删除，见 §13.5 |

其余检查通过：所有新增的 include 都被使用；两个宽度宏都有使用点；
`kMaxCacheEntries`、`psd_sanitize_utf8`、`mods_wide_to_utf8` 均有调用。

---

## 17. （历史记录）最初对中文问题的错误分析

修好乱码后中文能正确显示，但**字号明显偏大、上下被裁切**，与相邻 ASCII 数字不匹配。

根因在 [data/fonts/fonts.xml](../data/fonts/fonts.xml) 的回退链：
```
Aseprite (点阵像素字体 aseprite_font.png，仅拉丁字符，字高约 9px)
  └─ fallback → Unicode  size=14      ← 汉字走这里，14px TrueType，比行高还大
       └─ fallback → Unicode Japanese (msjh.ttc = 微軟正黑體，繁体取向)
```

**已排除**：`fonts.xml` 与官方安装版**逐字节相同**（仅 CRLF/LF 行尾差异），
官方也没有中文语言包。所以**不是我们构建的配置问题**，是 upstream 的通用行为。

可选修法：
1. 只调 `size`（14 → 10/11）—— 一行改动，能解决裁切和大小不匹配，但仍是抗锯齿矢量字
2. 换**像素中文字体**（Ark Pixel 方舟像素 / Fusion Pixel 缝合像素 / Zpix 最像素，均开源）
   + `FontHinting` 关抗锯齿（[font_info.h:85](../src/app/fonts/font_info.h:85) 有 `antialias()`）
   —— 真正像素化，但需引入字体文件并确认许可

---

## 10. 待办

- [x] 首次编译验证 F2/F3
- [x] 缩略图列开关的 UI 入口（表头按钮，S12）
- [x] PSD 图层可见性（§12.7）
- [x] 多语言 + 字体回退（S11/S13）
- [x] 一键编译启动脚本（run.cmd）
- [x] 代码冗余审查（§16）
- [ ] **F1：`mods/file/psd_encoder.cpp` 导出**，按 §5.1 表格移植 ← 下一步
- [ ] **F1：S3 接缝**（flags + `onSave` 转调）← 下一步
- [ ] F1：**图层蒙版**，方案见 §12.8（submodule 改动）
- [ ] F1：修 `lsct` 虚假图层 bug（§12.6）
- [ ] F1：**ZIP 解压**（见 §4.1.1，用 `third_party/zlib`），否则 16/32bit 的真实 PS 文件会静默出错
- [ ] F1：CMYK/Lab 色彩模式转换
- [x] 缩略图开关图标 —— 占位图已被采纳为正式图标，不再更换
- [ ] S5：`SelectLayerBounds` 命令注册（让 Lua 插件也能调）
- [ ] 跑 `tests/` 回归，确认插件支持无损
- [ ] 考虑：图层组行是否合成子图层缩略图（当前留空）

---

## 11. F2/F3 验证记录（2026-07-27）

### 11.1 截屏的坑 ★
Aseprite 用 Skia/GPU 合成，**普通 GDI 截屏抓到全黑**。必须用
`PrintWindow(hwnd, hdc, PW_RENDERFULLCONTENT=2)` 抓 DWM 合成结果。
另外 NVIDIA overlay 会不时抢焦点，自动化点击前需要
`BringWindowToTop` + `SetForegroundWindow` 重新置前。

### 11.2 测试素材
用 Lua API 批处理生成（顺便验证了插件/脚本支持无损）：
- `build/bin/mods_test.aseprite` —— 4 图层 + 1 图层组，内容位置各异
- `build/bin/mods_frames.aseprite` —— 2 图层 × 2 帧，帧间内容位置不同 + 帧2 缺 cel

生成脚本思路：`Sprite(32,32)` → `newLayer/newGroup/newCel` → 逐像素 `drawPixel` → `saveAs`。

### 11.3 结果

| 验证项 | 结果 |
|---|---|
| 缩略图列出现在最左侧 | ✅ |
| 表头开关（眼睛/锁/连续/齿轮/洋葱皮）与各行图标对齐 | ✅ P2a 的整体右移正确 |
| 图层组行（无 cel）留空且不崩 | ✅ |
| 缩略图内容/位置正确（画布内相对位置保留） | ✅ |
| 活动行高亮覆盖缩略图格 | ✅ |
| **Ctrl+单击缩略图 → 精确选中图层内容边界** | ✅ 蚂蚁线贴合 10×10 内容，非整画布 |
| **Ctrl+Shift+单击 → 加选** | ✅ 两个图层边界同时选中 |
| 状态栏提示（P7） | ✅ `Layer 'GreenBar' -- Ctrl+click to select its content (...)` |
| **换帧后缩略图刷新（P8）** | ✅ 红块位置随帧变化；帧 2 无 cel 的图层变空白 |
| Lua 脚本引擎（插件支持） | ✅ `-b --script` 正常执行 |


---

## 18. 首次 upstream 同步实测（2026-09-10）

`35c35e645` → `375989a61`，**38 个提交，约 7 周**。

### 18.1 结果：零冲突 ✅
接缝最小化策略经受住了第一次真实同步。上游对我们接缝文件的改动情况：

| 接缝文件 | 上游改动次数 |
|---|---|
| `src/app/ui/timeline/timeline.cpp`（12 个改动点，最大接缝） | **0** |
| `src/app/file/psd_format.cpp` | **0** |
| `data/extensions/aseprite-theme/theme.xml` ×2 | **0** |
| 根 `CMakeLists.txt` / `src/CMakeLists.txt` / `.gitignore` | **0** |
| `src/psd` submodule 指针 | **没动** |
| `src/app/CMakeLists.txt` | 2（git 自动合并成功） |

### 18.2 流程（已验证可用）
```
# 1. submodule 先提交（它最脆弱，游离改动会被 submodule update 冲掉）
cd src/psd && git add -A && git commit && cd ../..
# 2. 主仓库按逻辑分组提交
git add ... && git commit
# 3. 合并
git fetch upstream && git merge upstream/main
```
⚠️ **合并前工作区必须干净**。我们和上游都改了 `src/app/CMakeLists.txt`，
脏工作区会让 merge 直接拒绝。

### 18.3 ★同步中发现的上游缺陷（S14）★

上游 `443209de5 Avoid registering extensions for disabled formats` 给
[src/dio/detect_format.cpp](../src/dio/detect_format.cpp) 加了：
```cpp
#ifdef ENABLE_PSD
  if (ext == "psd" || ext == "psb") return FileFormat::PSD_IMAGE;
#endif
```
但 CMake 里**只补了 WebP 的定义**：
```cmake
target_compile_definitions(dio-lib PUBLIC -DENABLE_WEBP)   # 有
if(ENABLE_PSD)
  target_compile_definitions(app-lib PUBLIC -DENABLE_PSD)  # 只给了 app-lib
endif()
```
`detect_format.cpp` 属于 **dio-lib**，拿不到 `ENABLE_PSD` →
**即使 `ENABLE_PSD=ON`，PSD 文件也完全不被识别**。
上游因为默认 `off` 所以没暴露。已加 `target_compile_definitions(dio-lib PUBLIC -DENABLE_PSD)`。

> 📌 **教训**：同步后不能只看"编译过了"就算完。
> 上游给某个特性加编译期守卫时，要确认**所有**用到该守卫的 target 都拿到了宏。

### 18.4 另一个坑：`bin/data/strings.git` 陈旧产物
关掉 `ENABLE_I18N_STRINGS` 后，`build/bin/data/strings.git/` **不会自动删除**，
而 `Strings::availableLanguages()` 同时扫描 `strings/` 和 `strings.git/`
→ 那 21 种未发布语言又回来了。需手动 `rm -rf build/bin/data/strings.git`
（或 `run.cmd --clean`）。

### 18.5 同步后验证清单（全部完成）
- [x] 编译通过
- [x] PSD 仍能识别并正确导入（尺寸/中文名/可见性）
- [x] 语言数 = 23
- [x] 缩略图列 / 开关按钮 / 中文字体 GUI 复验
- [x] `tests/` 回归：**67 个 Lua 脚本测试 + 4 个 CLI 测试全部通过**
- [x] 已推送到 `origin`（Mornia-source/aseprite）

### 18.6 跑测试套件的方法（本仓库路径含空格，有坑）
`tests/run-tests.sh` 多处 `$ASEPRITE`、`cd $1` 未加引号，含空格的路径会崩。
本卷未启用 8.3 短名，解决办法是建一个无空格路径的目录联接：
```powershell
New-Item -ItemType Junction -Path "$env:TEMPsetest" -Target "<repo>uildin"
```
```bash
cd tests   # 必须在 tests/ 目录内，脚本用相对路径 scripts/...
ASEPRITE=/c/Users/Cherry/AppData/Local/Temp/asetest/aseprite.exe bash run-tests.sh
```
`cli/save-as.sh` 仍会因 `cd $1` 失败 —— **环境问题，不是回归**。
脚本遇错即 `exit 1`，所以能跑到它就说明前面全过了。


---

## 19. 工具不透明度（接缝 S15）

**需求**：画笔、橡皮擦、轮廓工具在顶部选项栏加不透明度。

### 19.1 现状调查（结论和直觉相反）
`InkOpacityField` **本来就在** context bar 里，只是被这个条件挡住：
```cpp
showOpacity = supportOpacity && ((isPaint && (hasInkWithOpacity || hasImageBrush)) || isEffect);
hasInkWithOpacity = ((isPaint && tools::inkHasOpacity(toolPref->ink())) || isEffect);
```
而 `inkHasOpacity()` 只对 `ALPHA_COMPOSITING` / `LOCK_ALPHA` 为真，
工具默认墨水却是 `SIMPLE`（[pref.xml:354](../data/pref.xml)）。

**★ 橡皮擦其实早就支持了 ★** —— `EraserInk::isEffect()` 返回 **true**
（[inks.h:334](../src/app/tools/inks.h)），一个事实连锁解决三处：
- `showOpacity` 里 `|| isEffect` 成立 → **控件本来就显示**
- `tool_loop_impl.cpp:268` 的 `!m_ink->isEffect()` → 不透明度**不会被打回 255**
- `adjustToolInkDependingOnSelectedInkType` 要求 `isPaint && !isEffect`
  → 橡皮擦的墨水**不会被替换**
且 EraserInk 已完整实现不透明度（255 走 CopyInk，否则 Transparent/MergeInk）。

⇒ 真正缺的只有**画笔和轮廓**这类停留在 SIMPLE 墨水的 paint 工具。

### 19.2 为什么不能只是"把控件显示出来"
[tool_loop_impl.cpp:268](../src/app/ui/editor/tool_loop_impl.cpp:268)：
```cpp
// Ignore opacity for these inks
if (!tools::inkHasOpacity(params.inkType) && m_brush->type() != kImageBrushType &&
    !m_ink->isEffect()) {
  m_opacity = 255;
}
```
SIMPLE 墨水是直接替换像素的，不透明度**被强制打回 255**。
只显示控件会得到一个"调了没反应"的假控件。

### 19.3 做法（方案 A：自动提升墨水）
`src/app/mods/tools/tool_opacity.{h,cpp}`：
- `tool_offers_opacity(tool)` —— 对"纯 paint 工具"（`isPaint && !isEffect`）返回真
- `promote_ink_for_opacity(tool, opacity)` —— 不透明度 < 255 且墨水为 SIMPLE 时，
  提升为 `ALPHA_COMPOSITING`（正是手动操作等价的墨水），并遵循 `shareInk` 偏好

**只升不降**：调回 255 不会改墨水，避免把用户刻意选的墨水悄悄改掉。

**为什么只对 `isPaint && !isEffect` 提升**：因为只有这类工具的墨水会被
`adjustToolInkDependingOnSelectedInkType` 按 inkType 重映射。
对 effect 类（橡皮擦/模糊/涂抹）改 inkType 无意义，
且橡皮擦若被误判成 paint 会**变成画笔**——这是本次最大的坑。

### 19.4 三处接缝（context_bar.cpp）
| 点 | 位置 | 内容 |
|---|---|---|
| 1 | include 区 | `#ifdef ENABLE_MODS` 引入头文件 |
| 2 | `InkOpacityField::onValueChange()` 末尾 | 调 `promote_ink_for_opacity()` |
| 3 | `showOpacity` 表达式 | `\|\| mods::tool_offers_opacity(tool)` |

### 19.5 验证
铅笔选中时选项栏出现「不透明度：100%」（原本完全没有该项）。

### 19.6 踩坑：CMake 缓存变量不随 option() 默认值变化
把 `ENABLE_I18N_STRINGS` 的默认值改回 `off` 后，**缓存里仍是 ON**
（`option()` 不覆盖已存在的缓存项），FetchContent 继续尝试更新已被删除的
`strings.git` 目录并报 `Failed to get the hash for HEAD`。
⇒ `run.cmd` 现在**显式传 `-DENABLE_I18N_STRINGS=OFF`**，并需清理
`build/_deps/clone_strings-*`。改选项默认值时都要注意这一点。


---

## 20. 调色板色条（接缝 S16/S17/S18）

**需求**：三条细长色条固定在现有调色板上方；两端各一个方形色块，
左键单击色块填入前景色、右键填入背景色；两端都有色时中间出现**两条**渐变带，
左键取色到前景、右键到背景；视图菜单可开关，默认开。

### 20.1 设计取舍
- **两条渐变带 = 两种插值**：上=RGB 线性，下=HSV（色相走最短弧）。
  两者只在**中间调**分歧，而中间调正是取色最常用的区域 —— 一次给出两种选择。
- **持久化用全局配置**（`[Mods] PaletteBarN{L,R}`），不写进 .aseprite。
  理由：这是取色工具而非文档数据，切换文档应保留；也不污染文件格式。
  代价：Aseprite 只在**正常退出**时写 ini，被强杀（如 `run.cmd` 的 taskkill）会丢。
- **位置**：`ColorBar` 是垂直 Box，插在 `m_tilesHBox` 与 `m_splitter` 之间
  → 视觉上正好在调色板上方。

### 20.2 UI 必须用官方绘制函数
最初用 `fillRect`+`drawRect` 手绘，风格与软件割裂。正确做法：
- 色块：`draw_color_button()`（[modules/gfx.h](../src/app/modules/gfx.h)）——
  官方色块渲染，自带主题描边、透明棋盘格、hover 态
- 渐变带：套同一组 9 宫格边框 `theme->parts.colorbar0..3`
  （即 `draw_color_button` 内部用的那组）

### 20.3 ★两个坐标/绘制陷阱★

**(1) `childrenBounds()` 是父坐标，不是 client 坐标**
`onPaint` 用 client 坐标（原点 0,0），而 `childrenBounds()` 返回相对父控件的坐标。
用错会导致**背景画对了、内容全部画到可视区外**（现象：控件占了位但看不到东西）。
→ 用 `clientChildrenBounds()`；鼠标坐标也要 `- bounds().origin()` 转过去。

**(2) `gfx::Rect::shrink()` 原地修改并返回 `*this`**
```cpp
const gfx::Rect inner = area.shrink(scale);  // ← area 也被缩小了！
```
[laf/gfx/rect.h:215](../laf/gfx/rect.h:215) 签名是 `RectT& shrink(const T&)`。
后果：边框画在已缩小的矩形上，渐变色**溢出到边框外**。
→ 先复制再 shrink。

**(3) 圆角边框 + 方形填充 = 四角溢出**
边框是圆角矩形，颜色填的是方形，四个角会露在圆角外。
→ `clear_rounded_corners()` 把四角各 1×guiscale 的方块用背景色补回。

### 20.4 验证
- 三条色条显示在调色板上方，行间留白 ✅
- 左键/右键填色块 ✅
- 两条渐变带（RGB / HSV 可辨） ✅
- 从渐变带左键取色到前景 ✅
- `app.command.ShowPaletteBars()` 可被 **Lua 插件调用** ✅，菜单加载无告警 ✅


---

## 21. 打包（[package.cmd](../package.cmd)）

```
package.cmd            先编译再打包到 distpackage.cmd --nobuild  直接打包 buildin 现有产物
```

产出 `dist\Aseprite-mods-<版本>-win64{,.zip}`，约 **16.5 MB**。

### 21.1 包内容
| 项 | 说明 |
|---|---|
| `aseprite.exe` | 21 MB |
| `icudtl.dat` | Skia 的 ICU 数据 |
| `data/` | 主题、字体、23 种语言、widgets、扩展、`data/mods/icons` |
| `README.txt` | 功能说明 + 已知限制 + 许可声明 |

**刻意排除**：`*.pdb`（约 160 MB 调试符号）、`gen.exe`（构建期代码生成器）、
`data/strings.git`（关掉 `ENABLE_I18N_STRINGS` 后残留的空目录，
但**语言扫描器仍会读它**，见 §18.4）、测试用的 `*.lua` / `*.psd`。

### 21.2 自包含性（已验证）
`dumpbin /dependents` 显示只依赖 Windows 系统 DLL —— 静态链接
（`CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded`），**无需 VC 运行库**。
实测解压到全新目录可直接运行：版本号正确、PSD 导入正常
（268×80 / 中文图层名 / 4 隐藏）、`app.command.ShowPaletteBars()` 可调用、GUI 中文正常。

### 21.3 版本号
来自 `aseprite.exe --version`，而该字符串由 **configure 时**的 `git describe` 生成
（上游 `cac270ceb`）。所以**提交之后要重新 configure**，否则版本号是旧的。
带 `-dirty` 后缀表示打包时工作区不干净。

### 21.4 ⚠️ 许可
Aseprite 由 Igara Studio S.A. 以 **EULA** 授权，**不是**开源许可：
- **2(b) Distribution**：不得向第三方分发副本
- **2(g) Source code**：只能为**个人目的**编译和修改源码

即"自己编译自用/备份"允许，**分发编译产物给他人是明文禁止的**。
`README.txt` 里附了这段声明和官方购买链接。


---

## 22. 萨卡兹语（整活功能，接缝 S19）

在语言列表里加一个 **`Sakarz 萨卡兹语`**：文本用**英文原文**，靠**换字体**把拉丁字母
显示成《明日方舟》卡兹戴尔文字。

### 22.1 做法
| 组成 | 内容 |
|---|---|
| `data/strings/sarkaz.ini` | en.ini 的逐字复制，只改 `[_] display_name` |
| `data/mods/fonts/EndfieldByButan.ttf` | 14.2 KB，**238 个码位，完整覆盖可打印 ASCII**（字母+数字+标点） |
| 接缝 S19 | 语言为 `sarkaz` 时，把主题字体换成该字体 |

**语言显示名从 ini 的 `[_] display_name` 读取**
（[strings.cpp:71](../src/app/i18n/strings.cpp:71)），不需要改代码。

### 22.2 ★接缝位置选得好★
[skin_theme.cpp](../src/app/ui/skin/skin_theme.cpp) 里**上游本来就有**
"用户自定义字体覆盖主题字体"的逻辑（`pref.theme.font()` / `miniFont()`）。
我们的覆盖紧跟其后，且**只在用户没有显式设置字体时**生效
—— 用户的字体选择永远优先。改动只有 include + 一个 `#ifdef` 块。

### 22.3 字体选择的演进
| 字体 | 大小 | 码位 | 结果 |
|---|---|---|---|
| ~~Sarkaz.ttf~~ | 4.7 KB | 54 | 仅 A-Z/a-z。数字标点回退系统字体，**数值保持可读** |
| **EndfieldByButan.ttf** | 14.2 KB | 238 | 全 ASCII。**数字也变成异世界文字**，数值框不可读 —— 沉浸感更强 |

⚠️ **退路**：两种字体都不含 CJK，所以语言名里的 `萨卡兹语` 四个汉字会经
Skia 自动替换（§13.5）用系统字体渲染 —— 界面全变成异世界文字后，
仍能靠这四个汉字在语言下拉里找回来。**这是有意为之，别把显示名改成纯拉丁。**

### 22.4 像素化
`FontData::setAntialias(false)` + `FontHinting::Normal`。
实测菜单栏文本区**只有 2 种颜色**（纯黑 + 背景色），边缘为硬像素，
与主题的点阵字体观感一致。

### 22.5 切换方式
`编辑 > 偏好设置 > 常规 > Language`，或改
`%APPDATA%\Asepriteseprite.ini` 的 `[general] language = sarkaz`。

> 📌 换 data/ 下的文件后要 `run.cmd --reconfigure`（glob 在 configure 时求值，§13.3），
> 且**旧文件不会从 `build/bin` 自动删除** —— 换字体时需手动清理，否则会混进打包。


---

## 23. 语言切换的实时生效（接缝 S20 / S21）

### 23.1 两个独立问题
| 现象 | 根因 | 接缝 |
|---|---|---|
| 切走后仍是萨卡兹**字体** | 字体在主题加载时选定，换语言不重载主题 | S20 |
| 切换后**文本**不变 | XML 文本在构造时就把 string id 丢掉了 | S21 |

### 23.2 S20：字体
模块内用 `g_applied` 记录"当前主题是用萨卡兹字体构建的"，
与 `sarkaz_language_active()` 比对，不一致就 `ui::set_theme()` 重新生成。

⚠️ **必须延迟执行**：`Strings::LanguageChange` 有多个监听者
（[tool_box.cpp:171](../src/app/tools/tool_box.cpp:171) 重载工具、
[keyboard_shortcuts.cpp:95](../src/app/ui/keyboard_shortcuts.cpp:95) 重置键表、
main_window 重载菜单）。`set_theme()` 会重建所有控件，
同步调用等于在信号级联**中途**把 UI 抽走。
→ 用 `ui::execute_from_ui_thread()` 推迟到当前事件之后。

### 23.3 ★S21：文本重译 —— 根因是信息被丢弃★
```cpp
// xml_translator.cpp:21 -- 构造时解析，只返回译文
if (value[0] == '@') return Strings::Translate(value + 1);
// widget_loader.cpp -- 只存译文
widget->setText(m_xmlTranslator(elem, "text"));
```
控件身上**没有保留 string id**，所以语言变了之后**任何刷新都不可能重译**。
这就是为什么 stock `MainWindow::onLanguageChange()` 只有
`m_menuBar->reload()` —— 菜单栏能变是因为它整个从 gui.xml 重建。
换主题走同一个 `ui::set_theme()`，同样不重译。**上游没有全局重译路径可复用。**

**做法**：把丢掉的 id 记下来。
| 位置 | 内容 |
|---|---|
| `XmlTranslator::stringId()` | 新增，返回解析后的 id（prefix 规则留在原处，避免在调用点复制） |
| `mods/i18n/retranslate.*` | `I18nTextProperty` 挂在控件上存 id；`retranslate_all()` 递归重查 |
| `widget_loader.cpp` | 2 处 `setText` 之后挂属性（buttonset item + 通用属性填充） |
| `main_window.cpp` | `onLanguageChange()` 里对 manager 根控件调用 |

只在文本真的变了时才 `setText`，避免让整棵树无谓失效。

**覆盖不到**（需重启）：C++ 里直接 `setText(Strings::xxx())` 的地方、
tooltip（存在 TooltipManager 而非控件上）、已构造的下拉项。

---

## 24. 自建更新服务器（接缝 S22）

### 24.1 官方已有的基础设施（几乎不用自己写）
| 组件 | 位置 |
|---|---|
| HTTP 请求 + XML 响应解析 | [src/updater/check_update.cpp](../src/updater/check_update.cpp) |
| 后台线程、`waitdays` 节流、启动次数统计 | [src/app/check_update.cpp](../src/app/check_update.cpp) |
| 回调 `onNewUpdate(url, version)` | [check_update_delegate.h](../src/app/check_update_delegate.h) |
| 首页"有新版本"提示按钮 | home_view |

需要 `ENABLE_UPDATER=ON`（上游默认就是 on）。

### 24.2 为什么不用官方的 `CUSTOM_WEBSITE_URL`
[info.c:19](../src/ver/info.c:19) 里它替换的是 `WEBSITE` **本身**，
而下载页、贡献者页都是从 `WEBSITE` 拼出来的：
```c
#define WEBSITE_DOWNLOAD     WEBSITE "download/"
#define WEBSITE_CONTRIBUTORS WEBSITE "contributors/"
#define WEBSITE_UPDATE       WEBSITE "update/?xml=1"
```
用它会把这些链接一并指向我们的服务器。
⇒ 新增 `MODS_UPDATE_URL`，**只 `#undef` + 重定义 `WEBSITE_UPDATE`**。

### 24.3 用法
```
cmake -B build -DMODS_UPDATE_URL="https://你的域名/aseprite/update?xml=1"
```
⚠️ **URL 必须自带查询串**（`?xml=1` 之类）——
[check_update.cpp:104](../src/updater/check_update.cpp:104) 直接往后拼 `&uuid=...`，
没有 `?` 会拼成非法 URL。

服务器返回的 XML：
```xml
<update latest="0" type="major" version="1.3.18.5-99"
        url="https://你的域名/aseprite-mods-1.3.18.5-99-win64.zip" waitdays="1" />
```
- `latest="1"` → 已是最新
- `type` → `critical` / `major`
- 版本比较用 `base::Version`，`localVersion < serverVersion` 才提示

### 24.4 实测（本地 Python 服务器）
```
REQ: /update?xml=1&inits=263&exits=262
```
首页右上角出现「新的 Aseprite v9.9.9 可用！」按钮 —— **整条链路验证通过**。

### 24.5 还没做的：下载与安装
官方只做到**通知**，`onNewUpdate` 把 url/version 存进 preferences 就结束了。
要真正"自动在线更新"还需要：
| # | 内容 |
|---|---|
| B | 下载 zip（复用 `net::HttpRequest`，带进度） |
| C | **完整性校验** —— 至少 SHA-256，最好签名验证（公钥编进程序） |
| D | 应用更新 —— Windows 上程序不能覆盖自身，需要一个 helper：主程序退出后替换文件再重启 |
| E | UI：提示 / 进度 / 失败回滚 |

> ⚠️ **安全**：这是一条能在本机下载并执行任意代码的通道。
> 服务器被入侵或走明文 HTTP 等于交出机器。HTTPS + 校验和 + 签名**不是可选项**。
> ⚠️ **许可**：更新分发的仍是编译后的 Aseprite 二进制，受 EULA 2(b) 约束（见 §21.4）。

---

## 25. 冗余审查（第二轮，2026-09-10）

统计 mods 模块导出的 13 个函数在模块外的调用点：

| 结果 | 处理 |
|---|---|
| 12 个有调用（1~4 处） | 保留 |
| `sarkaz_language_active()` **0 处** | 只在模块内用了 2 次却暴露在公开头文件 → 收进匿名 namespace |

### 25.1 上游同步难度（相对 upstream/main）
改动的**官方文件只有 11 个**：
`timeline.cpp`(+154) / `psd_format.cpp`(+90) / `theme.xml`×2(+35) /
`main_window.cpp`(+21) / `context_bar.cpp`(+18) / `skin_theme.cpp`(+17) /
`app/CMakeLists.txt`(+17) / `color_bar.*`(+28) / `commands_list.h`+`gui.xml`(+4) /
`ver/*`(S22)

上次合并 38 个上游提交**零冲突**，纪律有效。三个风险点：
1. **`timeline.cpp`** —— 12 个改动点集中在列布局，上游若重构图层面板必冲突
2. **`src/psd` submodule** —— 提交只在本地，仓库对外不可构建
3. **`widget_loader.cpp` / `xml_translator`（S21 新增）** —— UI 基础设施，动的频率低但一动就是核心路径


---

## 26. 帮助菜单精简 + 关于对话框 + 标题栏（接缝 S23/S24/S25）

### 26.1 帮助菜单只留「关于」（S23）
原有 8 个条目全部指向 aseprite.org 上描述**官方产品**的资源，
而本构建不是官方产品，留着会误导。

**安全性已验证**：[app_menus.cpp:396-405](../src/app/app_menus.cpp:396) 会在
非 DRM 构建下删除 `enter_license` 相关条目 ——
用的是 `findChild()`（返回空则 `delete nullptr`，安全）
和 `m_groups.find()`（找不到就跳过 erase）。
另外 `help_readme`/`help_docs`/`help_news`/`help_about` 这些 group **代码里零引用**。
⇒ 删掉这些条目不会破坏任何逻辑。**但 `<menu id="help_menu">` 必须保留**
（[app_menus.cpp:791](../src/app/app_menus.cpp:791) 用它设置 `m_helpMenuitem`）。

### 26.2 关于对话框（S24）
官方内容**原样保留**（标题、作者/译者链接、Igara 版权、官网），
下方用分隔线隔开我们自己的部分：私有构建声明、
**与 Igara Studio 无从属关系**的声明、EULA 与购买正版提示、本构建源码链接。

> 📌 **不在这里列新增功能** —— 功能会持续增加，写进对话框就得一直维护。

文案做成可翻译字符串（`[about]` 段的 `mods_*`，en + zh_Hans），
与软件其余部分一致 —— about.xml 的 string id prefix 是 widget id `about`
（[widget_loader.cpp:93](../src/app/widget_loader.cpp:93)）。

「Open Source Projects」链接**已删除** —— 它指向 `docs/LICENSES.md`，
而本工作区删掉了该文件，链接在我们的构建里是死的。

> ⚠️ `about.xml.h` 由 gen 从 about.xml 生成，删掉控件后 `window.licenses()`
> 成员就不存在了，**必须同步删掉 [cmd_about.cpp](../src/app/commands/cmd_about.cpp)
> 里的 Click 绑定**，否则编译失败。

### 26.3 标题栏后缀（S25）
```
cmake -B build -DMODS_TITLE_SUFFIX="内部使用  严禁外传"
```
在 [app.cpp:820](../src/app/app.cpp:820) 追加，位置在架构后缀
（`(x64)`/`(x86)`）**之后**，保证永远在最末。
结果：`Aseprite v1.3.18.5-16-g... - 内部使用  严禁外传`

---

## 27. 造字语言（§22 扩展为三种）

`sarkaz_font.*` 已重构为表驱动的 [conlang_font.*](../src/app/mods/ui/conlang_font.cpp)，
避免为每种语言复制一份模块。新增语言只需往 `kFonts` 表加一行 + 一个 ini。

| 语言 | 显示名 | 文本底本 | 字体 | 覆盖 |
|---|---|---|---|---|
| `sarkaz` | Sarkaz 萨卡兹语（Kazdel） | 英文 | EndfieldByButan.ttf | 全部可打印 ASCII（含数字） |
| `seaborn` | Seaborn 海嗣文（Ægir） | 英文 | AgeFonts001.ttf | 字母+数字，标点仅 ` %-./` |
| `farnorth` | Far North Runes 极北卢恩文字（Sami） | **挪威尼诺斯克语** | FarNorthRunes-Heavy.ttf | 全 ASCII + ÆØÅÄÖ + **Þ Ð** |

### 27.1 ★为什么 farnorth 用尼诺斯克语而不是芬兰语★
原计划用芬兰语，但上游 strings 仓库的 **`fi.ini` 只有 2 字节 —— 是空占位文件**，
芬兰语翻译根本没做。可选的北欧语言实际完成度：

| 语言 | 大小 |
|---|---|
| `fi`（芬兰语） | **2 bytes（空）** |
| `nn`（尼诺斯克） | 75,874 |
| `da`（丹麦语） | 75,414 |
| `sv`（瑞典语） | 78,315（**不在官方 23 种内**） |

选 `nn`：完整、**已在我们发布的 23 种语言内**（无需额外引入）、
北欧语系、且 FarNorthRunes 覆盖它全部特殊字符。

### 27.1.1 ★造字语言的 ini 只需要一行★
`Strings::loadLanguage()` **总是先加载 en.ini 作为底本**再覆盖目标语言
（[strings.cpp](../src/app/i18n/strings.cpp)）：
```cpp
m_strings.clear();
loadStringsFromDataDir(kDefLanguage);   // en 永远先加载
m_default = m_strings;
if (langId != kDefLanguage) loadStringsFromDataDir(langId);
```
⇒ 以英文为底本的语言（sarkaz / seaborn）**只需写 `[_] display_name`**，
其余全部自动回退到英文。原先复制整个 en.ini（2078 行）是多余的，
而且是**会过期的快照** —— 英文加了新字符串后，快照里没有的部分反而正常，
但快照里过时的旧值会覆盖新值。已精简为 14 行。

`farnorth` 例外，必须保留完整的 nn.ini 内容 —— 它的底本是尼诺斯克语，英文兜底不了。

### 27.2 退路仍在
三个字体都不含 CJK，所以显示名里的中文（`萨卡兹语`/`海嗣文`/`极北卢恩文字`）
会经 Skia 自动替换用系统字体渲染 —— 界面全变成异世界文字后，
仍能靠中文在语言下拉里找回来。**别把显示名改成纯拉丁。**


---

## 28. src/psd submodule 的 fork（2026-09-10，已解决）

### 28.1 问题
中文图层名的修复（§12.4 的 A）在 `src/psd` 里，而 `.gitmodules` 指向
`https://github.com/aseprite/psd.git` —— 我们的提交 `080e999` **不在那里**。

后果（当时已取证：`git branch -r --contains 080e999` 返回空）：

| 场景 | 结果 |
|---|---|
| 本机开发 | 正常（对象在本地 submodule 仓库里） |
| 他人 / 换机器 `clone --recursive` | ❌ 拉不到该 SHA，`src/psd` 空目录，**编译失败** |
| 本机误跑 `git submodule update` | ❌ 试图 checkout 不存在的 SHA，**修复被冲掉** |
| GitHub 网页 | 显示为无法解析的断链 |

即：**仓库处于"只有这一台机器能编译"的状态**。

### 28.2 处理
```
gh repo fork aseprite/psd --clone=false     # -> Mornia-source/psd
cd src/psd && git push fork HEAD:main       # 推上我们的提交
# .gitmodules: url -> https://github.com/Mornia-source/psd.git
git submodule sync -- src/psd
git remote set-url origin <fork>            # submodule 内部也切过去
```

> ✅ **许可**：`src/psd` 是 **MIT**（LICENSE.txt: *"free of charge... to use, copy,
> modify, merge, publish"*），fork 并公开发布**完全合规** ——
> 与外层受 EULA 约束的 Aseprite 主体不同，这一点要分清。

### 28.3 验证（全新克隆实测）
```
git clone --depth 1 https://github.com/Mornia-source/aseprite.git <tmp>
git submodule update --init src/psd
→ Submodule path 'src/psd': checked out '080e999...'
→ decoder.cpp 中 mods_wide_to_utf8 引用 2 处 ✓
```
**仓库现在对外可构建。**

### 28.4 后续同步上游 psd 的方法
fork 里保留 upstream 远端即可：
```
cd src/psd
git remote add upstream https://github.com/aseprite/psd.git
git fetch upstream && git rebase upstream/main
git push --force-with-lease origin main
cd ../.. && git add src/psd && git commit    # 更新父仓库的 gitlink
```


---

## 29. ZIP 压缩解码（2026-09-10）

### 29.1 为什么这是最高优先级
```cpp
case CompressionMethod::ZIPWithoutPrediction:
  // TODO
  break;
```
两个分支**什么都不做就 break** —— delegate 一条扫描线也收不到，
图层是空的，而且**不报任何错**。从用户角度看就是"导入成功了但图层没了"。
Photoshop 对 16/32 位**必用** ZIP，8 位也常用。

### 29.2 实现
| 部分 | 说明 |
|---|---|
| `mods_inflate()` | zlib 解压到确切的期望字节数；返回 false 而非抛异常，让调用方能按通道报告 |
| `mods_unpredict()` | ZIP-with-prediction 的差分还原：逐行累加。8 位按字节、16 位按大端字累加 |
| `ImageData::dataLength` | **新增字段**。ZIP 流不像 raw/RLE 能从图像尺寸推出边界，必须被告知确切长度 |

**长度从哪来**：图层通道有 `channel.length`（调用方 `readLayersAndMask` 已经用它算
`fileEnd`），传进去即可。

### 29.3 zlib 依赖做成可选
`src/psd` 原本是零依赖的独立库（C++11），也能单独构建。
所以 `psd/CMakeLists.txt` 只在 zlib 目标存在时链接并定义 `PSD_HAS_ZLIB`：
```cmake
if(TARGET ZLIB::ZLIB)
  target_link_libraries(psd ZLIB::ZLIB)
  target_compile_definitions(psd PRIVATE PSD_HAS_ZLIB)
elseif(TARGET zlibstatic) ...
```
单独构建时 ZIP 仍不支持（与改动前一致），**不破坏该库的独立性**。

### 29.4 未支持的两处（**明确报错，不再静默**）
| 情况 | 行为 |
|---|---|
| 32 位深的 ZIP 通道 | 抛错。32 位用的是字节平面重排 + 差分，与 8/16 位方案不同 |
| **无图层**的 PSD 且合成图为 ZIP | 抛错。合成图段读到 EOF，而 `FileInterface` 没有取文件大小的接口 |

后者影响面很小：合成图只在 PSD **完全没有图层记录**时才被使用。

### 29.5 验证方法（可复用）
用 Python 生成两个 ZIP PSD，像素是**可预测的图案**
（R=x*16, G=y*16, B=128, A=255），导入后用 Lua **逐像素比对**：
```
zip_nopred : 校验 256 像素  不符 0  ✓
zip_pred   : 校验 256 像素  不符 0  ✓
```
> 📌 造 PSD 时踩的坑：图层与蒙版段的结构是
> `[layer info 长度][layer info][全局蒙版信息长度]`，
> 漏掉最后那个 4 字节会让 decoder 读到垃圾并抛 `Unexpected opacity for mask`。

回归：真实 PS 文件（RLE+Raw）、带图层组的 PSD、异常文件报错路径 —— 均正常。


---

## 30. PSD 导出（接缝 S3，2026-09-10）

`src/app/mods/file/psd_encoder.{h,cpp}`。帧策略按早先约定：**只导出当前帧**。

### 30.1 写出的内容
| 项 | 说明 |
|---|---|
| 格式 | 8 位 RGB（4 通道 RGBA），任何源色彩模式都转成它 |
| 图层 | 与 Aseprite 一一对应；**图层组**写成"分隔符(lsct=3) → 子层 → 具名折叠记录(lsct=1/2)" |
| 名称 | Pascal 字符串 **+ `luni` 块（UTF-16BE）** —— 中文名只能靠后者往返 |
| 混合模式 | 反向映射表（`psd_blendmode_to_ase` 的逆） |
| 不透明度 | `layer.opacity * cel.opacity / 255`（PSD 没有 per-cel 不透明度） |
| 可见性 | flags 的 bit 1 |
| 压缩 | 全部 RLE（PackBits），图层通道与合成图都是 |
| 多帧 | 用 `setIncompatibilityError()` 告知"只保存了当前帧"，不静默丢弃 |

### 30.2 ★写 PSD 时的三个坑★
1. **全局图层蒙版信息段不可省** —— 图层与蒙版段的结构是
   `[layer info 长度][layer info][全局蒙版信息长度]`。漏掉最后那个 4 字节，
   读取方会一路读进后面的字节，报 `Unexpected opacity for mask`。
2. **必须写 `luni`** —— Pascal 字符串是未指定代码页的，非 ASCII 名字只有
   靠 `luni` 才能往返（这正是我们在 §12.3 修好读取的那个块）。
3. **PackBits 的字面量长度** —— 遇到连续 3 个相同字节才切回 run，
   否则短 run 反而更费空间。

### 30.3 顺带修好的导入缺陷（§12.6.1 的兑现）
`onLayersAndMask` 原先按索引把 `layersInfo.layers[i]` 配对 `m_layers[i]`：
前者含组记录、后者只有图像层，**只要文件里有一个组，数量就对不上**，
被 `size()==size()` 整块跳过 → **带组的 PSD 混合模式和图层不透明度全丢**。

改法：在 `onBeginLayer` 里**当场**应用（那时记录和它产生的图层都在手上），
不再事后按索引猜。同时 `linkNewCel()` 把 cel 位置硬设成 (0,0)，
改为记住当前记录的左上角。

### 30.4 验证
往返测试：造一个含**图层组、中文名、50% 不透明度的 MULTIPLY 图层、隐藏层**的精灵
→ 导出 PSD → 用 Python 解析字节确认写对（`blend=mul opacity=128 flags=0x02`）
→ 再导入 → 属性全部恢复 → **合成结果逐像素比对：384 像素完全一致**。

回归：真实 PS 文件、ZIP 文件、带组 PSD 均正常。


---

## 31. 图层蒙版（2026-09-10）

Aseprite 没有"图层蒙版"这个概念，所以只能**烘进 alpha** —— 这是唯一能让蒙版
遮住的部分真的被遮住的办法。

### 31.1 两处缺陷（第二处此前没被发现）
1. **蒙版数据块被整段跳过**（`readLayerRecord` 里 `seek(tell + maskLength)`）
2. ★**蒙版通道按图层尺寸读取**★ —— 蒙版有**自己的矩形**，通常与图层不同。
   也就是说这些通道**本来就在被错误解码**，与有没有人用它无关。

### 31.2 实现
| 位置 | 内容 |
|---|---|
| `psd.h` | `LayerRecord` 增加 `hasMask` / 蒙版矩形 / `maskDefaultColor` / `maskFlags`，以及 `isMaskDisabled()`（flags bit 1） |
| `decoder.cpp` | 解析 18 字节的蒙版块；`-2`/`-3` 通道改用蒙版矩形的尺寸 |
| `psd_format.cpp` | `onImageScanline` 截获蒙版通道存入独立平面；`onEndLayer` 调 `applyMask()` 乘进 alpha |

**蒙版矩形外**用 `maskDefaultColor` 填充 —— 这是 PSD 对"蒙版没覆盖到的区域"的定义。

**索引色**没有逐像素 alpha 可缩放，只能二值处理（<128 置为透明索引），已注明。

### 31.3 验证（三种情形）
| 情形 | 结果 |
|---|---|
| 蒙版只覆盖左半边、默认色=0 | 左 128 像素不透明、右 128 像素透明，异常 0 |
| 全覆盖的**渐变**蒙版（值=x*17） | alpha 精确等于 `0,17,34,...,255` |
| **蒙版被禁用**（flags bit 1） | alpha 全 255，蒙版正确忽略 |

回归：真实 PS 文件、带图层组的 PSD 均正常。

## §32 Plugin docking panels (`app.panel`)

Scripts could only open floating `Dialog` windows. `app.panel{}` docks one into
the main window instead, next to the timeline and the color bar.

**API**

```lua
app.panel{ dialog=<Dialog>, id="unique-id", title="Shown title", side="right" }  -- "left"|"right"|"bottom"
app.closePanel("unique-id")  --> true if a panel was closed
```

Re-registering an id replaces the previous panel, so a script can be re-run
without stacking copies.

**Why it adopts a Dialog instead of defining its own widgets.** Every widget
`Dialog` offers then works in a panel with no second implementation to keep in
step with upstream, and scripts already know the API. The cost is a lifetime
rule: the panel borrows the dialog's grid, so the script must keep the dialog
referenced (a global) while the panel is docked. `close()` returns the grid to
its original parent, so the dialog is still usable afterwards.

**Files**

| File | Role |
|---|---|
| `src/app/mods/ui/plugin_panel.{h,cpp}` | `PluginPanel : ui::VBox, app::Dockable`; the registry of live panels |
| `src/app/mods/script/panel_api.{h,cpp}` | `App_panel`, `App_closePanel` |
| `src/app/mods/script/dialog_content.h` | declares the one bridge function |
| `docs/examples/panel_demo.lua` | demo |

**Seams**

| Id | File | What |
|---|---|---|
| S26 | `src/app/script/dialog_class.cpp` | `app::mods::dialog_content()` -- reaches a `Dialog`'s grid |
| S27 | `src/app/script/app_object.cpp` | registers `panel` / `closePanel` in `App_methods[]` |
| S28 | `src/app/script/engine.cpp` | `PluginPanel::closeAll()` before `close_all_dialogs()` |

S26 is the awkward one. `Dialog` is declared inside an anonymous namespace in
`dialog_class.cpp`, so it cannot be named from another namespace. The bridge is
therefore split: `mods_dialog_content_impl()` sits in `app::script` proper --
where the anonymous namespace's names are still visible, and where it gets
external linkage -- and a three-line `app::mods::dialog_content()` at the end of
the file forwards to it. Both halves are inside `#ifdef ENABLE_MODS`. If
upstream ever moves `Dialog` out of the anonymous namespace, the forwarder can
collapse into one function.

`MainWindow::customizableDock()` was already public upstream, so docking needs
no seam of its own.

## §33 在线更新：下载 / 校验 / 安装（接缝 S29）

§24 只做到「服务器说有新版本」。这一节把 B/C/D/E 四步补齐。

### 33.1 复用了什么
官方**已经写好**了下载安装对话框 [aseprite_update.cpp](../src/app/ui/aseprite_update.cpp)
和它的 [aseprite_update.xml](../data/widgets/aseprite_update.xml)，
但引擎在闭源的 `drm/` 库里，我们没有，所以整个功能在我们的构建里是死的。

⇒ **只复用 XML 布局**（`gen::AsepriteUpdate` 照常生成），引擎自己写。
好处：没有新增任何 widget XML，上游改这个对话框我们零维护。

### 33.2 清单是 sidecar，不是 XML 属性
校验和必须来自服务器。最直接的做法是往 `<update>` XML 上加属性，
但那个 XML 由 [src/updater/check_update.cpp](../src/updater/check_update.cpp) 解析 ——
**上游文件**，加属性就等于每次合并都要重新打补丁。

⇒ 改成读 `<包 URL>.json` 这个 sidecar：
```json
{ "sha256": "<64 位十六进制>", "size": 16745600, "version": "1.3.18.5-26" }
```
`package.cmd` 打包时自动生成，和 zip 放在一起上传即可。

> ⚠️ PowerShell 5.1 的 `Set-Content -Encoding utf8` **会写 BOM**，JSON 解析器不吃。
> 打包脚本改用 `[System.IO.File]::WriteAllText`；读取侧也顺手跳过 BOM。

### 33.3 安全边界
| 措施 | 位置 |
|---|---|
| 只接受 `https://` | `is_secure_update_url()`，清单和包各查一次 |
| SHA-256 必须匹配才解包 | `Installer::run()`，Windows CNG (`bcrypt`) 实现 |
| 摘要格式不合法一律不算匹配 | `sha256_equal()` 要求两边都是 64 位十六进制 |
| 拒绝 `..` / 绝对路径 / NTFS 流 | `safe_entry_name()` |

摘要只能证明「这个包确实是服务器要发布的那个」，
**不能**证明包里的东西是安全的 —— 所以路径检查照做。

### 33.4 为什么安装要靠一个批处理
Windows 不允许替换**正在运行**的可执行文件，所以换文件必须发生在我们退出之后。
`Installer::apply()` 往临时目录写一个 `apply-update.cmd` 并启动它：

1. 轮询 `tasklist` 等我们的 PID 消失
2. `robocopy` 把现有安装备份一份
3. `robocopy` 把新版覆盖上去
4. 覆盖后 `aseprite.exe` 不存在 → 用备份**回滚**
5. 重启，然后另起一个进程删掉整个工作目录（含脚本自身）

几个坑：
- **robocopy 的退出码 < 8 都算成功**，所以判断写 `if errorlevel 8`，不是 `errorlevel 1`
- 用户可能在退出时**取消**（有未保存的文件）。等待循环因此有上限：
  约 600 次 ≈ 10 分钟，超时就清理走人，不动已装好的版本
- 批处理**没有**转义引号的办法，路径里含 `"` 或 `%` 直接拒绝执行（`batch_quote()`）

### 33.5 文件与接缝
| 文件 | 作用 |
|---|---|
| `src/app/mods/updater/sha256.{h,cpp}` | SHA-256（Windows CNG） |
| `src/app/mods/updater/update_download.{h,cpp}` | 清单获取 + 带进度/可中断的下载 |
| `src/app/mods/updater/update_install.{h,cpp}` | 校验、解包、生成并启动 helper |
| `src/app/mods/ui/update_dialog.{h,cpp}` | 串起以上三步的对话框 |
| `package.cmd` | 生成 `<zip>.json` 清单 |

| Id | 文件 | 内容 |
|---|---|---|
| S29 | [home_view.cpp](../src/app/ui/home_view.cpp) | 「有新版本」按钮改为打开我们的对话框（8 行，`#elif defined(ENABLE_MODS) && defined(ENABLE_UPDATER)`） |

进度靠一个计数用的 `std::streambuf` 包住输出流实现 ——
`net::HttpResponse::write()` 不是虚函数，但**流是我们给的**，
于是不用改 net-lib 就能拿到进度。

### 33.6 已验证
| 项 | 结果 |
|---|---|
| `sha256_file()` 对 1 MB 随机数据 | 与 `sha256sum` 逐字节一致 |
| 文件不存在 | 返回空串（空串永远不匹配 ⇒ 不会安装） |
| `sha256_equal` 大小写无关 / 拒绝短摘要 / 拒绝空串 | ✅ |
| `manifest_url_for` 带与不带查询串 | `a.zip.json` / `a.zip.json?t=1` |
| `is_secure_update_url` | `https`/`HTTPS` 通过；`http`/`file`/空 拒绝 |
| `package.cmd` 生成的清单 | sha256 与 size 与实际 zip 一致 |

**未离线验证**（需要真实服务器，留给实机测试）：
下载进度、解包、helper 替换与回滚。

## §34 文件关联 + 资源管理器缩略图（帮助 → 文件关联）

### 34.1 几乎全是官方现成的
| 组件 | 位置 | 状态 |
|---|---|---|
| 缩略图 COM DLL（`IThumbnailProvider`，MIT） | [src/desktop/win](../src/desktop/win) | 有，但默认 `ENABLE_DESKTOP_INTEGRATION=OFF` 不编译 |
| 注册 DLL + 右下角图标叠加（`TypeOverlay`） | [desktop/win/helpers.h](../src/desktop/win/helpers.h) | 有 |
| 扩展名 → `AsepriteFile`（图标、打开命令、DDE） | [app/win/file_associations.cpp](../src/app/win/file_associations.cpp) | 有 |
| 首选项里的缩略图开关 | [cmd_options.cpp](../src/app/commands/cmd_options.cpp) | 有 |

**缺的是官方安装器负责的那一步** —— 我们是免安装包，没有人去调用它们。
新命令只是把这几块串起来，**没有重写任何注册逻辑**。

### 34.2 不需要「检索本机所有文件」
关联是**按扩展名**注册的（`HKCU\Software\Classes\.aseprite` → `AsepriteFile`），
一次注册对本机所有同扩展名文件生效，无需扫描磁盘。

### 34.3 用户选择（UserChoice）
如果用户以前在「打开方式」里给 `.aseprite` 选过别的程序，Windows 会记在
`...\FileExts\.aseprite\UserChoice`，**带哈希保护，只有系统设置能写**。
此时我们的注册不生效。**不伪造哈希**（那正是 Windows 禁止的行为），
而是检测出来后提示用户，并提供按钮打开 `ms-settings:defaultapps`。

### 34.4 注意
- 全部写在 **HKCU**：不需要管理员权限，不影响本机其他账户
- 免安装包**移动了文件夹**，注册表里的路径就失效了 → 重新执行一次即可
- `.ase` 也是 Adobe Swatch Exchange（色板交换）的扩展名，关联后它们也会由 Aseprite 打开
- 「移除」只删指向 `AsepriteFile` 的关联，别的程序已占用的保持不动

### 34.5 缩略图 DLL 会被资源管理器锁住 → 影响 §33 更新器
资源管理器加载 DLL 后，文件无法被覆盖。§33 的更新脚本原本用 robocopy 整体覆盖，
遇到被锁的 DLL 会失败 ⇒ 触发**整体回滚** ⇒ **更新永远装不上**。
已修：主拷贝 `/XF aseprite-thumbnailer.dll`，DLL 单独尽力拷贝，失败就保持旧版本。

### 34.6 已验证（不碰注册表）
写了个测试程序直接 `LoadLibrary` + `DllGetClassObject` + `IInitializeWithStream`
+ `IThumbnailProvider::GetThumbnail`：64×48 的 `.aseprite` → 256×192 缩略图
（保持比例），四角像素与画布渐变完全一致。
**注册 / 关联 / 叠加图标**需要改注册表，留给实机测试。

## §35 图层转帧（图层 → 图层转帧）

`src/app/mods/commands/cmd_layers_to_frames.cpp`，一次撤销即可完全恢复。

| 规则 | 理由 |
|---|---|
| **最下面的图层 = 第 1 帧**，往上依次 | 与 Photoshop「从图层建立帧」一致，PSD 动画就是这么画的 |
| 执行前询问**升序（从下往上）/ 降序（从上往下）**；脚本可传 `order="ascending"\|"descending"` 跳过询问 | 两种画法都常见 |
| 时间轴选中 ≥2 个图层 → 只转换选中的；否则全部 | 与「合并图层」的选择约定一致 |
| 分组展开成其中的图层；被清空的分组一并删除 | 原本就是空的分组不动 |
| **隐藏图层也包含** | PSD 动画通常只显示一帧、其余全隐藏 |
| 图层不透明度 × cel 不透明度 → 新 cel 不透明度 | 合并到单一图层后，图层级属性只能落在 cel 上 |
| 混合模式丢弃 | cel 没有混合模式 |
| 取每个图层**当前帧**的 cel | PSD 导入只有一帧 |
| 瓦片图层、参考图层跳过 | 需要先转像素 / 不是作品本体 |

已验证：4 层（含隐藏、分组、50% 不透明度、各自偏移）→ 4 帧顺序、位置、
不透明度全部正确，空分组被移除，撤销后图层与帧数完全恢复；
选中 2 层时只转换这 2 层，其余不动。

## §36 「自动裁掉画布周围空白」—— 官方已有，未重复实现

**精灵 → 修剪**（`AutocropSprite`，[autocrop.cpp](../src/app/util/autocrop.cpp) `get_trimmed_bounds`）：
逐帧渲染所有可见图层，取非背景像素的并集包围盒，把画布裁到这个大小，可撤销。
与需求完全一致，因此没有新增命令。

## §37 中文输入法（IME）

**现象**：文本框里用中文输入法打不出字。

**根因**：输入法要能组字，`WM_KEYDOWN`（`wParam == VK_PROCESSKEY`）必须经过
`TranslateMessage` 交给输入法。[laf/os/win/event_queue.cpp](../laf/os/win/event_queue.cpp)
只在定义了 `LAF_WITH_IME` 时才这么做 —— 而这是 laf 的 CMake 选项，**默认 OFF**。

**修复**：`run.cmd` 加 `-DLAF_WITH_IME=ON`。**零源码改动**，走的是上游自带的代码路径：
- 文本框获得焦点时，[entry.cpp](../src/ui/entry.cpp) / [textedit.cpp](../src/ui/textedit.cpp)
  已经在调用 `setTextInput(true, 光标屏幕位置)`
- `ime_manager.cpp` 把候选框放到光标正下方
- 不在文本框里时（画布上），输入法按键被丢弃而不是误触快捷键

> ⚠️ 与 `ENABLE_I18N_STRINGS` 一样，改 CMake 选项后需要 `run.cmd --reconfigure`。

已验证：`build.ninja` 包含 `ime_manager.cpp`；`aseprite.exe` 依赖 `IMM32.dll`，
导入 `ImmGetContext` / `ImmSetCompositionWindow`。实际输入留给实机测试。

## §38 选择 → 孤立像素

`src/app/mods/commands/cmd_select_isolated_pixels.cpp`。
选中当前 cel 中**上下左右都没有完全同色像素**的像素，替换当前选区；状态栏提示选中数量。

| 规则 | 理由 |
|---|---|
| 只看上下左右 4 邻域，**斜角不算** | 按需求定义；斜角相接的杂点仍是杂点 |
| 颜色必须**完全相同**（原始像素值相等） | 无容差 |
| 透明像素永远不是孤立像素，也不算匹配的邻居 | 透明 = 没有像素 |
| 背景图层没有透明，所有像素都参与 | |
| 图像边缘外 = 没有邻居 | |
| 瓦片图层禁用 | cel 里存的是瓦片编号，不是颜色 |

已验证（批处理）：单点、同色相邻对、仅斜角相接、异色相邻、边角像素、cel 偏移 —— 选中结果与预期逐点一致。

## §39 对称绘画（中心 / 旋转 / 曼陀罗 / 螺旋）

### 39.1 官方已有什么，缺什么
官方已经有：水平、垂直、双轴、两条对角、八向对称，以及画布上可拖动的两条参考线
（线两端各有一个拖动手柄，位置按文档保存在 `symmetry.x_axis / y_axis`）。
**缺的是任意角度的对称**：中心(180°)、N 向旋转、旋转加镜像、螺旋。

### 39.2 用户可见的行为
- 工具栏最右侧常驻一组对称控件（`mods::SymmetryBar`），任何工具下都可见：
  **模式下拉框**（官方 7 种 + 我们的 4 种合并成一个列表）、**份数**、**角度**、**「...」菜单**（把中心重置到画布中心 / 视图中心，复用官方字符串）
- 官方那排对称按钮在本构建里隐藏（它只对部分工具显示，也放不下带参数的模式）
- 模式：
  | 模式 | 含义 |
  |---|---|
  | 中心 180° | 绕中心旋转 180° |
  | 旋转 N | 绕中心旋转 N 份（N = 2~32） |
  | 曼陀罗 N | N 份旋转 + N 条镜像线，共 2N 份；角度 = 镜像线的朝向 |
  | 螺旋 N | 第 k 份 = 原笔画绕中心转 k·角度，并缩小为 0.85^k；角度 = 相邻两份之间的转角（可为负） |
- 参考线：两条可拖的中线（官方的），**中心处另有一个手柄，一次拖动同时移动两条线**；
  旋转画射线，曼陀罗画镜像线，螺旋画螺旋曲线。属于对称本身的线用实线，仅标记位置的中线用半透明
- 选「关闭」只是关掉；再用官方的切换命令打开，会回到上次选的模式

### 39.3 设计
**所有笔画都经过 `Symmetry::generateStrokes()`**（包括 `intertwine.cpp` 里算范围那一处），
所以只在它的开头接一个入口，官方的 switch 一行不动。

我们的模式不放进官方的 `SymmetryMode` 枚举（它是 4 个位标志，15 个值已经用满）。
改为：模式和份数/角度存在**全局 ini**（`[mods_symmetry]`，不动 pref.xml），
中心沿用文档里已有的两条线。官方代码怎么看待文档模式由两个小适配函数决定：

| 函数 | 激活我们的模式时返回 | 用途 |
|---|---|---|
| `symmetry_mode_for_tools()` | `BOTH` | 让笔刷循环建出 Symmetry 对象、让两个拖动手柄出现 |
| `symmetry_mode_for_guides()` | `NONE` | 不再叠画官方那套参考线 |

好处：文档里保存的官方模式**原封不动**，关掉我们的模式立刻回到原样；
官方的 `SymmetryMode` 命令改的是文档模式，在我们的模式激活期间不起作用（先在工具栏里选回官方模式）。

**坐标**：画笔的几何中心 → 绕对称中心做线性变换 → 四舍五入回光标像素。
偶数尺寸画笔因此和官方镜像完全一致。

**画笔图案的朝向**：变换恰好是正方形的 8 种旋转/镜像之一时，复用官方的 `SymmetryIndex`
（自定义图案笔刷会跟着转）；其他角度只移动笔刷，**不旋转它的图案**。

### 39.4 接缝
| Id | 文件 | 内容 |
|---|---|---|
| S30 | [tools/symmetry.cpp](../src/app/tools/symmetry.cpp) | `generateStrokes()` 开头调用 `mods::generate_symmetry_strokes()` |
| S31 | [ui/editor/tool_loop_impl.cpp](../src/app/ui/editor/tool_loop_impl.cpp) | 建 Symmetry 对象时用 `symmetry_mode_for_tools()` |
| S32 | [ui/editor/editor.cpp](../src/app/ui/editor/editor.cpp) | 官方参考线用 `symmetry_mode_for_guides()`；块末尾画我们的参考线 |
| S33 | [ui/editor/standby_state.cpp](../src/app/ui/editor/standby_state.cpp) | 拖动手柄的判断用 `symmetry_mode_for_tools()` |
| S34 | [ui/context_bar.cpp](../src/app/ui/context_bar.cpp) + context_bar.h | 官方对称按钮常隐藏；末尾加 `mods::SymmetryBar`；新增 `onResize()` 把它移到右边缘 |
| S35 | [ui/editor/standby_state.cpp](../src/app/ui/editor/standby_state.cpp) | 中心手柄：生成、按下、悬停光标（3 处） |

文件在 `src/app/mods/symmetry/`（数学、设置、笔画生成、参考线、拖动中心状态）和
`src/app/mods/ui/symmetry_bar.*`。

### 39.5 已验证
| 项 | 结果 |
|---|---|
| 数学 vs 官方八向 | 用官方 `calculateSymmetricalStroke()` 的算术逐字对照：8 种笔刷形状 × 整数/半整数中心 × 网格点，**22 万次比较 0 差异**（位置和笔刷变换索引都一致） |
| 真实笔刷循环：曼陀罗 N=4 vs 官方八向 | 不对称的 3×2 图案笔刷，折线笔画，**264 个像素、哈希完全相同** |
| 中心 180° | 图像对半转不变，0 差异 |
| 旋转 N=4 | 图像转 90° 不变，0 差异（带不对称图案笔刷） |
| 旋转 N=6（1×1 笔刷） | 转 180° 不变，0 差异 |
| 螺旋 N=3、30° | 点击 (30,20) 得到 (30,20)(27,16)(24,14)，与手算一致 |
| 关闭对称 | 只画原笔画 |
| 不改官方行为 | 官方八向的输出在加入我们的代码前后不变 |

比较时跳过了官方自己有取整误差的情形（对角镜像在两条轴一条在整数线、一条在半整数线上，
以及中间结果落到负坐标时官方向零取整），那些情形我们的结果是几何上精确的。

**界面截图已确认**（独立配置目录启动，截窗口）：下拉框在工具栏最右端；曼陀罗显示份数/角度/「...」，画布上有镜像线、中心手柄和边缘手柄；螺旋显示螺旋曲线；中文界面文字正常。
**仍需手动测**：下拉框切换、份数/角度输入、中心手柄拖动、切换语言后控件文字。

### 39.5.1 踩过的坑：为什么不能用「可伸缩占位」把控件推到右边
`ContextBar::onSizeHint()` 把宽度提示固定为 0。Box 布局把剩余宽度 = 总宽 - 提示宽度，所以任何可伸缩子控件都会被分到**整条栏的宽度**，排在它后面的控件被推到栏外面，什么都看不到。
（实测日志：占位 337 到 1003，对称控件落在 x=1003，而栏只覆盖 80 到 742。）
改法：对称控件不可伸缩，`ContextBar::onResize()` 布局完成后调用 `alignToRightEdge()` 把它移到右边缘。
另一个坑：裸的 `Widget(kGenericWidget)` 会把自己画成黑色，要占位用 `ui::BoxFiller`。
另外，对称控件**不贴窗口右边缘**，而是对齐画布（舞台）的右边缘：上下文栏横跨整个中央区域，右端在工具栏那一列上方，所以对齐位置 = 上下文栏右边缘 - 工具栏宽度。这个值布局当下就能算出，不依赖编辑器是否已排好。（试过「等编辑器排好后再对齐一次」，但在空闲状态下移动后不会自动重绘，放弃。）

### 39.6 已知限制
- 旋转角不是 90° 的整数倍时，笔刷**图案**不跟着转（位置是对的）；圆形/方形普通笔刷看不出区别
- 矩形、椭圆这类形状工具：副本是以旋转后的两个角点为对角的**轴对齐**形状，
  不是旋转的矩形（官方的对角对称有同样的限制）
- 螺旋的缩放系数固定为 0.85，没有开放为选项
- 设置在程序正常退出时写盘，被强杀会丢（和色条一样）

---

## 40. 自由变换（四角透视）

- 在可编辑的普通像素图层建立选区后，用「编辑 → 自由变换」或 `Ctrl+Alt+T`（macOS：`Cmd+Option+T`）进入。
- 拖动任意角可独立调整透视，拖动选区内的像素可平移；Enter 应用，Esc 取消。原来的 `Ctrl+T` 和普通选区缩放、旋转、斜切保留。
- 用同一投影反向采样像素与选区蒙版，最近邻保留原色；只接受非退化的凸四边形。普通像素图层支持 RGB、灰度、索引色，不对瓦片索引做透视变换。
- 参考附件仅含程序与资源，未使用其中的二进制代码或资源。本实现复用现有浮动选区、预览、提交和撤销路径。

| Id | 文件 | 内容 |
|---|---|---|
| S36 | `src/app/CMakeLists.txt`、`commands_list.h`、`data/gui.xml`、`data/strings/{en,zh_Hans}.ini` | 注册命令、菜单、快捷键和中英文标签 |
| S37 | `src/app/transformation.h/.cpp` | 在原仿射变换上保存局部角点偏移，验证输入 |
| S38 | `src/app/ui/editor/{editor.h,editor.cpp,handle_type.h,moving_pixels_state.cpp,pixels_movement.cpp,transform_handles.cpp}`、`src/app/ui/context_bar.cpp` | 接入选区状态、四角命中和绘制、预览与蒙版重采样；隐藏不适用的仿射数值框 |

实现位于 `src/app/mods/commands/cmd_free_transform.cpp`、`src/app/mods/ui/free_transform.*`。

### 40.1 横纵分割与边缘锚点

自由变换时，在框内单击会沿该位置建立一横一纵两条分割线；两条线的四个端点均可拖动。框内按住拖动仍是整体平移。重复点击可继续细分；已有分割线附近只补充缺少的方向。每个方向最多 16 条分割线。

网格采用原透视变换内的分段双线性变形。内部交点由四边的锚点插值生成；新增分割线通过插值继承已有变形，不重新变换像素。预览、选区遮罩和提交共享同一采样路径，拒绝折叠、交叉和过大的目标范围。

| Id | 文件 | 内容 |
|---|---|---|
| S39 | `src/app/CMakeLists.txt`、`src/app/transformation.h/.cpp` | 接入网格模型、透视投影和扩展边界 |
| S40 | `src/app/ui/editor/{handle_type,transform_handles,moving_pixels_state,pixels_movement}.*` | 区分单击/平移，显示和拖动边缘锚点，接入像素与遮罩渲染 |

模型在 `src/app/mods/ui/warp_mesh.*`，像素采样在 `src/app/mods/ui/free_transform.*`，测试在 `src/app/warp_mesh_tests.cpp`。

## 41. 通过 Steam 启动魔改版（计时照常）

Steam 只看它启动的那个进程（及子进程）活着多久来计时。做法：把 Steam 目录里的
`Aseprite.exe` 换成一个小启动器 `AsepriteSteamLauncher.exe`（`tools/steam_launcher/`，
纯 C，静态链接，无窗口）。它读同目录 `aseprite-mods.txt` 第一行的路径，启动魔改版并
`WaitForSingleObject` 等它退出，参数原样转发，退出码原样返回。

- 没有改任何官方源码文件，无 seam。
- `install-steam-launcher.cmd [Steam 的 Aseprite 目录]` 备份原 exe 为 `Aseprite.exe.orig`
  （已有备份不覆盖），复制启动器并写 `aseprite-mods.txt`；`/undo` 还原。
- `package.cmd` 会编译启动器并和安装脚本一起放进 zip（`tools/steam_launcher/build.cmd`）。
- 限制：Steam 更新 / 验证文件会把官方 exe 还原，重新运行安装脚本即可。魔改版本身放在
  Steam 目录之外，所以不会被覆盖，也不会和自带的自动更新冲突。
- 验证：启动器 → `aseprite.exe --version`，退出码 0 且等待子进程结束。
- 路径提示：`aseprite-mods.txt` 缺失、路径不存在或指向启动器自身时，启动器弹出说明并打开
  文件选择框让用户重新选魔改版 `aseprite.exe`，选好后写回（Steam 目录不可写则写到
  `%LOCALAPPDATA%\AsepriteModsLauncher\`，读取时两处都找）。因此不运行安装脚本，手动把
  启动器改名成 `Aseprite.exe` 放进 Steam 目录也能用，首次启动会引导选择。
- 为什么不用 Steam「启动选项」：Windows 下启动选项只是追加给 `Aseprite.exe` 的参数，
  启动的仍是官方 exe，无法让它去跑脚本；所以必须替换 exe 本身。

## 42. 每次启动自动接管 Steam 版（S40）

`src/app/mods/steam/steam_relaunch.{h,cpp}`，在 `src/main/main.cpp` 解析完参数后、创建 `App` 之前调用
（seam **S40**，`#ifdef ENABLE_MODS`，仅 GUI 模式）。流程：

1. 以下任一成立就什么都不做、正常运行：环境变量 `ASEPRITE_MODS_STEAM`（启动器给子进程设置，
   防止循环）或 `ASEPRITE_MODS_NO_STEAM`；exe 旁没有 `AsepriteSteamLauncher.exe`（开发构建天然
   不触发）；exe 旁有空文件 `no-steam.txt`。
2. 读注册表 `HKCU\Software\Valve\Steam` 的 `SteamPath` / `SteamExe`；在 Steam 目录和
   `libraryfolders.vdf` 里的各个库里找 `appmanifest_431730.acf`（Aseprite 的 AppID），取
   `installdir`，确认有 `Aseprite.exe`。找不到就正常运行。
3. 把 Steam 的 `Aseprite.exe` 换成启动器（官方 exe 只备份一次为 `Aseprite.exe.orig`，靠启动器内嵌
   的 `AsepriteModsLauncher-stub` 字符串区分官方 exe 和旧版启动器），并把本 exe 的路径写进
   `aseprite-mods.txt`（每次对比、不同才重写，所以文件夹挪了也会自愈；Steam 更新/验证文件还原
   官方 exe 后下次启动也会自动重新替换）。任一步写失败（无权限、文件被占用）→ 正常运行。
4. **只有 Steam 客户端已经在运行时**才执行 `steam.exe -applaunch 431730 <原命令行参数>` 并立刻退出；
   Steam 启动启动器，启动器带着 `ASEPRITE_MODS_STEAM=1` 启动魔改版并等它退出。双击文件打开走同一
   条路。Steam 没开则直接正常启动，不会把 Steam 拉起来（第 3 步的替换照做，之后在 Steam 里点
   「开始」仍然是魔改版）。是否在运行：`HKCU\Software\Valve\Steam\ActiveProcess\pid` 非 0、进程
   存活且映像名是 `steam.exe`（Steam 崩溃后 pid 会残留，所以要核对进程）。

代价/限制：Steam 开着时每次启动多一次 Steam 往返；没有 Steam 版（本机验证环境即如此）完全不受影响。
未在装有 Steam 版的机器上端到端验证；解析和替换逻辑按上述步骤实现，`install-steam-launcher.cmd`
仍可手动使用。

## 43. 打包时清理旧版

`package.cmd` 在新包（文件夹、zip、清单）全部生成后调用 `tools/clean_dist.ps1`，删掉 `dist\` 里其它
`Aseprite-mods-*-win64` 文件夹 / zip / json。打包失败时不删。旧文件夹里有 `aseprite.ini`（放了便携
设置）或里面的程序正在运行时保留该文件夹。

