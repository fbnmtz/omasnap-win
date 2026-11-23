# Omasnap for Windows (omasnap-win)

Native Windows 10/11 port of [Omasnap](https://github.com/omacom/omasnap) — the super fast, beautiful screenshot and vector annotation overlay with Omarchy aesthetics.

Retains 100% of user experience, typography, vector tools, OCR, and floating pin cards while replacing all Linux/Wayland subsystems with high-performance Win32, DWM, and DirectX/DXGI APIs.

---

## Windows Platform Architecture (PAL)

`omasnap-win` replaces Wayland protocols with native Windows 10/11 Platform Abstraction Layers:

| Subsystem | Linux / Wayland Original | Windows 10/11 Port (`omasnap-win`) |
|---|---|---|
| **Screen Capture** | `wlr-screencopy` / `ext-image-copy-capture` | DXGI Desktop Duplication API + GDI `BitBlt` fallback with fractional High-DPI (`GetDpiForMonitor`) |
| **Window Bounds** | Hyprland IPC (`hyprctl -j clients`) | `EnumWindows` + DWM `DwmGetWindowAttribute` with `DWMWA_EXTENDED_FRAME_BOUNDS` (strips drop shadows) |
| **Overlays & Pins** | `wlr-layer-shell` / `LayerShellQt` | Win32 `WS_EX_TOPMOST \| WS_EX_TOOLWINDOW` with `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)` |
| **Clipboard** | `wl-copy` / `wl-paste` processes | Native Win32 Clipboard (`CF_DIBV5`, Registered `PNG` format, `CF_UNICODETEXT`) + `QClipboard` fallback |
| **Global Shortcuts** | Hyprland compositor keybinds | `RegisterHotKey` listener (PrintScreen, Ctrl+Shift+S, Alt+PrintScreen) |
| **Background Daemon** | None (compositor-spawned) | Windows System Tray (`QSystemTrayIcon`) daemon with `--tray` option |
| **Inter-Process Lock** | POSIX `flock` + `AF_UNIX` sockets | Win32 `CreateFileW` sharing modes + Qt `QLocalServer`/`QLocalSocket` (named pipes) |
| **Scroll Injection** | `/dev/uinput` / `wlr-virtual-pointer` | Win32 `SendInput` mouse wheel events (`MOUSEEVENTF_WHEEL`) |
| **Notifications** | `omarchy-notification-send` / `notify-send` | Windows Action Center Toast via PowerShell fallback & Tray balloon notifications |
| **OCR Text Engine** | Linux `/usr/bin/tesseract` | Windows Tesseract path discovery (`Program Files`, `LOCALAPPDATA`, bundled `tessdata`) |

---

## Requirements & Prerequisites

- **OS:** Windows 10 (Version 2004+ recommended for `WDA_EXCLUDEFROMCAPTURE`) or Windows 11 (64-bit).
- **Compiler:** MSVC (Visual Studio 2022 v17.0+) or MinGW-w64 (GCC 13+ / Clang 16+).
- **C++ Standard:** C++20 (`cxx_std_20`).
- **Framework:** Qt 6.5+ (Qt 6.8 recommended) with components:
  - `Qt6::Core`
  - `Qt6::Gui`
  - `Qt6::Widgets`
  - `Qt6::Concurrent`
  - `Qt6::Test` (for smoke tests)

---

## Building from Source

### Using CMake + Visual Studio / Ninja

```powershell
# 1. Clone repository
git clone https://github.com/fbnmtz/omasnap-win.git
cd omasnap-win

# 2. Configure with CMake
cmake -B build -G "Visual Studio 17 2022" -A x64

# 3. Build Release
cmake --build build --config Release --parallel

# 4. Run Offscreen Smoke Tests
ctest --test-dir build -C Release --output-on-failure
```

### Using PowerShell Scripts

```powershell
# Build
.\bin\build.ps1 -Config Release

# Test
.\bin\test.ps1 -Config Release
```

---

## Packaging a Portable Release

The included packaging script automates running `windeployqt`, collecting font assets, license notices, and preparing Tesseract language data:

```powershell
.\scripts\package.ps1 -Config Release -Zip
```

The resulting portable package will be created at:
- Folder: `dist\omasnap-win\`
- ZIP archive: `dist\omasnap-win-x64.zip`

---

## Usage and CLI Options

```powershell
# Launch System Tray daemon (recommended for hotkeys)
omasnap.exe --tray

# Smart capture (interactive region drag or click window)
omasnap.exe

# Specific capture targets
omasnap.exe --capture-region
omasnap.exe --capture-window
omasnap.exe --capture-fullscreen
omasnap.exe --scroll

# Annotate an existing image
omasnap.exe --file "C:\path\to\image.png"

# Annotate current image in Windows clipboard
omasnap.exe --clipboard

# Quick capture directly to file and clipboard without opening editor
omasnap.exe --copy --save
```

---

## Default Global Hotkeys (when running in Tray mode)

| Hotkey | Action |
|---|---|
| `PrintScreen` | Smart capture (region, window, or monitor) |
| `Ctrl + Shift + S` | Region selection capture |
| `Alt + PrintScreen` | Active window capture |
| `Shift + PrintScreen` | Fullscreen capture |

---

## Configuration

Configuration can be placed in `%APPDATA%\omasnap\omasnap.conf` or alongside `omasnap.exe`:

```ini
[output]
# Directory where screenshots will be saved (defaults to Pictures\Screenshots)
directory = C:\Users\Username\Pictures\Screenshots
filename = %Y-%m-%d_%H-%M-%S_%a.png

[editor]
# "overlay" (default fullscreen overlay) or "window" (floating window)
mode = window

[palette]
colors = #ff5555,#50fa7b,#f1fa8c,#bd93f9,#ff79c6,#8be9fd
```
