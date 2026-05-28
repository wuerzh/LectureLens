# LectureLens Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 从源码实现并本地构建 LectureLens，一个 Windows 10/11 x64 便携式屏幕放大器，避免直接信任别人发送的 exe。

**Architecture:** 程序使用纯 C / Win32。主窗口负责全局快捷键、置顶无标题栏窗口、拖动/拉伸命中、定时刷新；渲染层优先动态调用 Windows Magnification API，失败时使用 GDI `StretchBlt` 降级；配置层读取或自动生成 UTF-8 `config.ini`；输入层用 `SetCursorPos` + `SendInput` 做普通桌面软件中的点击/滚轮转发。

**Tech Stack:** Windows 10/11 x64, MinGW-w64 GCC, PowerShell, Win32 API, Magnification API, GDI, C11。

---

## 1. Trust Model

这份计划推荐分享源码和构建步骤，而不是只分享 `LectureLens.exe`。

- [ ] 收到项目后，先阅读源码，不先运行别人发来的 exe。
- [ ] 确认项目不需要管理员权限、不安装服务、不写注册表、不访问网络。
- [ ] 本地安装或使用可信的 x64 MinGW-w64 GCC。
- [ ] 在本机执行 `.\build.ps1`，由源码生成自己的 `dist\LectureLens.exe`。
- [ ] 只把自己本地编译得到的 exe 用于讲课现场。

## 2. File Structure

创建以下文件结构：

```text
build.ps1
config.ini
README.md
src/
  app_config.h
  app_config.c
  input_map.h
  input_map.c
  magnifier_math.h
  magnifier_math.c
  main.c
  renderer.h
  renderer.c
  window_hit_test.h
  window_hit_test.c
tests/
  test_core.c
```

职责划分：

- `src/main.c`：WinMain、DPI 感知、主窗口、全局快捷键、定时刷新、消息分发。
- `src/renderer.c`：Magnification API / GDI 渲染，金黄色圆角外框。
- `src/app_config.c`：默认配置、UTF-8 配置读取、缺失配置自动生成。
- `src/magnifier_math.c`：放大倍率、源区域、内容区、坐标映射、窗口尺寸调整。
- `src/window_hit_test.c`：无标题栏窗口的四角/边缘拉伸和 `Alt` 拖动命中。
- `src/input_map.c`：点击、右键、滚轮转发。
- `tests/test_core.c`：配置、快捷键、坐标、命中、边框颜色的自动测试。
- `build.ps1`：一键构建测试程序和正式 exe。

## 3. Implementation Tasks

### Task 1: Core Config

- [ ] 定义 `AppConfig` 和 `Hotkey`。
- [ ] 默认值必须为：

```ini
zoom=2.0
fps=30
window_width=520
window_height=320
click_mapping=true
exit_hotkey=Ctrl+Alt+Q
toggle_hotkey=Ctrl+Alt+W
lock_source_hotkey=Ctrl+Alt+E
zoom_out_hotkey=Ctrl+Alt+A
zoom_in_hotkey=Ctrl+Alt+S
window_shrink_hotkey=Ctrl+Alt+D
window_grow_hotkey=Ctrl+Alt+F
```

- [ ] 配置读取忽略 `;` 和 `#` 开头或行内注释。
- [ ] 支持 UTF-8 中文注释。
- [ ] 如果 exe 同目录没有 `config.ini`，启动时自动生成默认配置。
- [ ] 生成的配置文件必须包含移动说明、拉伸说明、金黄色圆角框说明。

### Task 2: Geometry And Tests

- [ ] 实现 `mag_compute_source_rect()`：源区域尺寸等于内容区尺寸除以放大倍率，并夹在虚拟屏幕范围内。
- [ ] 实现 `mag_map_framed_client_to_source()`：点击放大窗口时，先扣除 4px 外框内容区，再映射回原屏幕坐标。
- [ ] 实现 `mag_window_hit_test()`：四角和边缘使用 22px 命中热区；中心区域默认可点击，按住 `Alt` 时返回 `HTCAPTION` 用于拖动窗口。
- [ ] 实现固定金黄色外框颜色：`RGB(255, 210, 64)`。
- [ ] 在 `tests/test_core.c` 中覆盖默认快捷键、配置生成、坐标映射、边框内容区、固定金黄色外框、四角命中。

### Task 3: Window And Rendering

- [ ] 主窗口使用 `WS_POPUP | WS_EX_TOPMOST`，无标题栏。
- [ ] 使用 `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`；不可用时回退 `SetProcessDPIAware()`。
- [ ] 窗口区域使用 `CreateRoundRectRgn()` 做圆角。
- [ ] `renderer_init()` 动态加载 `Magnification.dll`，成功时创建 `WC_MAGNIFIER` 子窗口。
- [ ] 如果 Magnification API 不可用，则使用 GDI `StretchBlt()` 渲染放大内容。
- [ ] 无论使用哪种渲染后端，外层都绘制金黄色圆角框。

### Task 4: Hotkeys And Interaction

- [ ] 注册全局快捷键：

```text
Ctrl+Alt+Q  退出
Ctrl+Alt+W  显示 / 隐藏
Ctrl+Alt+E  锁定 / 取消锁定当前源区域
Ctrl+Alt+A  减小倍率
Ctrl+Alt+S  增大倍率
Ctrl+Alt+D  缩小窗口
Ctrl+Alt+F  放大窗口
```

- [ ] 不实现 `mode_hotkey`，不保留 `Ctrl+Alt+R`。
- [ ] 跟随模式下，源区域以鼠标位置为中心。
- [ ] 固定模式下，源区域以按 `Ctrl+Alt+E` 时的鼠标位置为中心。
- [ ] 鼠标位于放大窗口内部时，不更新跟随中心，避免画面追着自己跑。
- [ ] 点击、右键、滚轮映射到原屏幕位置；转发前临时隐藏放大窗口，转发后恢复。

## 4. Build And Verify

在 PowerShell 中执行：

```powershell
.\build.ps1
```

期望输出包含：

```text
Building core tests...
Running core tests...
All core tests passed.
Building portable magnifier...
Done: dist\LectureLens.exe
```

手动验证：

- [ ] 双击 `dist\LectureLens.exe`，窗口能显示且没有标题栏。
- [ ] 外框是固定金黄色圆角框。
- [ ] 按住 `Alt` 拖动窗口内部，可以移动窗口。
- [ ] 拖动四角和边缘，可以调整窗口大小。
- [ ] `Ctrl+Alt+Q` 退出。
- [ ] `Ctrl+Alt+W` 显示 / 隐藏。
- [ ] `Ctrl+Alt+E` 锁定 / 取消锁定源区域。
- [ ] `Ctrl+Alt+A/S` 调整倍率。
- [ ] `Ctrl+Alt+D/F` 调整窗口大小。
- [ ] 删除 `dist\config.ini` 后再次运行 exe，会自动生成配置文件。

## 5. Review Checklist

分享给别人前，建议检查：

- [ ] 源码中没有网络调用。
- [ ] 源码中没有注册表写入。
- [ ] 源码中没有安装服务、自启动、计划任务。
- [ ] 源码中没有管理员权限要求。
- [ ] 源码中没有 `mode_hotkey`、`Ctrl+Alt+R`、闪烁外框旧逻辑。
- [ ] `build.ps1` 只编译源码、运行测试、复制 `config.ini`。
- [ ] `dist\LectureLens.exe` 由接收者自己本地构建得到。

建议分享或上传 GitHub 的内容：

```text
.gitattributes
.gitignore
build.ps1
config.ini
GITHUB_UPLOAD_CHECKLIST.md
IMPLEMENTATION_PLAN.md
README.md
SECURITY.md
src/
tests/
```

不建议分享的内容：

```text
dist/
*.exe
```

原因：让接收者自己编译，可以把信任点从“相信别人发来的二进制”变成“审阅源码和构建脚本”。

## 6. Known Limits

- 便携版不使用 UIAccess，不保证管理员窗口、UAC 安全桌面、部分游戏、远程桌面、特殊渲染软件中的点击映射。
- 第一版只保证点击、右键、滚轮；不保证拖拽、文本选择、复杂手势。
- 不做安装程序、不做签名、不写注册表。
- 构建目标是 Windows 10/11 x64。
