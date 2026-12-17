<p align="center"><img src="modern/res/icon-256.png" width="96" alt="ResolutionHub icon"></p>

# ResolutionHub

**ResolutionHub is built on [Custom Resolution Utility (CRU)](https://www.monitortests.com/forum/Thread-Custom-Resolution-Utility-CRU) and [Scaled Resolution Editor (SRE)](https://monitortests.com/scaled-resolution-editor) by ToastyX.** All of the EDID, driver restart, reset and scaled resolution code comes from ToastyX's original programs, used under the GNU GPL v3. ResolutionHub is an unofficial, separate app. ToastyX does not make or support it.

ResolutionHub puts CRU, SRE and their helper tools in one 64-bit `ResolutionHub.exe` with a new interface. It needs no installer, DLLs or runtime, and runs as administrator.

## What it does

| Workspace | Original tool | What you edit |
|---|---|---|
| Monitors `CRU` | Custom Resolution Utility 1.5.3 | Each monitor's EDID override: detailed and standard resolutions, refresh rates, timings, extension blocks (CTA-861, DisplayID), HDR, FreeSync, HDMI data |
| Scaled resolutions `SRE` | Scaled Resolution Editor 1.0 | The list of resolutions the AMD or NVIDIA driver scales to your native panel |

Every function of the originals is kept: import, export (including the standalone EDID installer `.exe`), copy, paste, delete, reset, the driver restart and reset-all tools.

## New in ResolutionHub

- Home screen with live info for every display: mode, refresh rate, bit depth, color format, HDR state and peak brightness, connection, GPU, and the VRR range the monitor advertises.
- Top bar to switch between Home, Monitors and Scaled resolutions. Driver restart and Reset all are always one click away.
- Save and restart: saves, restarts the graphics driver, and goes back to the old settings after a countdown (15 s by default) unless you press Keep. Works for both workspaces.
- Undo and redo (Ctrl+Z, Ctrl+Y) per monitor and per GPU. Ctrl+S saves.
- Profiles per monitor and per GPU, saved as files.
- Scaled resolutions: quick-add buttons for common resolutions, and an aspect ratio helper that shows a resolution stretched or letterboxed on your panel.
- Monitors (Advanced): raw EDID hex view with diff, EDID installer page, and a timing preview with an HDMI and DisplayPort bandwidth check.
- Themes: OLED black (pure #000000, black and white), Windows gray and Light. Optional Mica backdrop and an animated background, both switchable in Settings.
- Optional update check against GitHub releases. It stays off until a repository is set in Settings.

Nothing runs in the background. No tray icon, no service, no startup entry.

## Command line

| Command | Replaces |
|---|---|
| `ResolutionHub.exe --restart [/q \| /r]` | restart.exe / restart64.exe (`/q` quiet, `/r` recovery mode) |
| `ResolutionHub.exe --reset-all [/q]` | reset-all.exe |
| `ResolutionHub.exe --install-edid <file> [/q]` | EDID installer, Install |
| `ResolutionHub.exe --reset-edid <file> [/q]` | EDID installer, Reset |
| `ResolutionHub.exe --self-test` | Built-in checks, exit code 0 = pass |

A copy renamed to `restart*.exe` or `reset-all*.exe` behaves like that tool.

## Build

Needs Visual Studio 2022 Build Tools (C++ workload, Windows 11 SDK), CMake and Ninja.

```powershell
.\modern\build.cmd
```

Output: `modern\build\ResolutionHub.exe`.

## Source layout

| Path | Contents |
|---|---|
| `CRU/` | Original CRU 1.5.3 source by ToastyX. The EDID model (`*Class.cpp`) compiles unchanged, with two additions in `DisplayClass` (snapshots, raw EDID access) |
| `SRE/` | Original SRE 1.0 model by ToastyX, compiled unchanged |
| `restart/`, `reset-all/`, `edid-installer/` | Original helper tools by ToastyX, compiled inside namespaces |
| `modern/src/` | ResolutionHub interface: window host, themes, editors, workspaces, live display info |
| `modern/third_party/imgui/` | Dear ImGui 1.91.9 (MIT) |
| `modern/tools/make_icon.py` | Generates the app icon |

## Settings and data

Settings, monitor profiles and GPU profiles live in `%APPDATA%\ResolutionHub`.

## License

GNU General Public License v3 or later, the license of CRU and SRE. See [LICENSE](LICENSE).

Custom Resolution Utility and Scaled Resolution Editor Copyright (C) ToastyX. This program comes with ABSOLUTELY NO WARRANTY. Editing EDID overrides or driver settings can leave a display blank until the change is reverted. Save and restart reverts on its own, and Reset all from safe mode removes every monitor override.
