<p align="center"><img src="modern/res/icon-256.png" width="112" alt="ResolutionHub icon"></p>

<h1 align="center">ResolutionHub</h1>

<p align="center"><b>A modern alternative to Custom Resolution Utility and Scaled Resolution Editor.</b><br>
CRU, SRE and their helper tools in one fast, portable 64-bit exe.</p>

<p align="center">
<a href="https://github.com/neonekki/ResolutionHub/releases/latest"><img src="https://img.shields.io/github/v/release/neonekki/ResolutionHub?style=flat-square&color=000000&label=download" alt="Download"></a>
<img src="https://img.shields.io/badge/Windows-10%20%7C%2011-000000?style=flat-square" alt="Windows 10 and 11">
<img src="https://img.shields.io/badge/license-GPLv3-000000?style=flat-square" alt="GPLv3">
</p>

> **Built on the work of ToastyX.** ResolutionHub uses the code of [Custom Resolution Utility (CRU)](https://www.monitortests.com/forum/Thread-Custom-Resolution-Utility-CRU) and [Scaled Resolution Editor (SRE)](https://monitortests.com/scaled-resolution-editor) by ToastyX, under the GNU GPL v3. All EDID, driver restart, reset and scaled resolution logic comes from ToastyX's programs. ResolutionHub is an unofficial app. ToastyX does not make or support it.

<p align="center"><img src="docs/home.png" width="860" alt="ResolutionHub home screen"></p>

## Download

1. Download just `ResolutionHub.exe` from the [latest release](https://github.com/neonekki/ResolutionHub/releases/latest).
2. Run it. It asks for administrator rights, like CRU.

No installer, no DLLs, no runtime. Nothing runs in the background: no tray icon, no service, no startup entry.

## Why ResolutionHub

| | CRU + SRE | ResolutionHub |
|---|---|---|
| Programs | CRU, SRE, restart, restart64, reset-all, EDID installer | One `ResolutionHub.exe` |
| Interface | Classic Win32 dialogs, fixed size, no DPI scaling | Resizable, DPI aware, light, dark and OLED themes, custom title bar |
| Safety net | Restart the driver and hope | Save and restart reverts after 15 s unless you press Keep |
| Undo | None | Ctrl+Z and Ctrl+Y per monitor and per GPU |
| Display info | None | Live mode, refresh, bit depth, HDR, GPU and VRR range per display |
| Timing presets | Picking one changes the numbers | Edited timings show which preset they match and stay editable |
| Refresh rate | New resolutions start at 60 Hz | One click sets the monitor's max refresh |
| Aspect ratios | Manual math | Helper with common ratios and a custom ratio, in both workspaces |
| Profiles | Export files by hand | Named profiles per monitor and per GPU |

Every function of CRU 1.5.3 and SRE 1.0 is kept: detailed and standard resolutions, extension blocks (CTA-861, DisplayID), HDR, FreeSync, HDMI data, import, export (including the standalone EDID installer `.exe`), copy, paste, delete, reset, driver restart and reset all.

## Workspaces

| Page | Replaces | What you edit |
|---|---|---|
| Home | | Live info for every display, both workspaces, and quick actions: Restart driver, Reset all, Settings |
| Monitors `CRU` | Custom Resolution Utility 1.5.3 | Each monitor's EDID override |
| Scaled resolutions `SRE` | Scaled Resolution Editor 1.0 | The resolutions the AMD or NVIDIA driver scales to your native panel |

The bottom bar keeps CRU's familiar actions: Restart driver, Reset all, Cancel, Apply and OK. Hover a button to see its CRU name.

## More features

- Editors open as centered dialogs sized to their content, like CRU.
- Disconnected monitors are hidden by default. A "Show disconnected" toggle brings them back.
- Advanced section for Monitors: raw EDID hex view with diff, EDID installer page, timing preview with an HDMI and DisplayPort bandwidth check.
- Quick-add buttons for common scaled resolutions, with a preview of stretched or letterboxed output.
- Themes: System (follows Windows), Light, Dark and OLED black (pure #000000). Optional Mica backdrop in Light and Dark, optional animated background in OLED.
- Optional update check against GitHub releases, off until enabled in Settings.

## Command line

| Command | Replaces |
|---|---|
| `ResolutionHub.exe --restart [/q \| /r]` | restart.exe / restart64.exe (`/q` quiet, `/r` recovery mode) |
| `ResolutionHub.exe --reset-all [/q]` | reset-all.exe |
| `ResolutionHub.exe --install-edid <file> [/q]` | EDID installer, Install |
| `ResolutionHub.exe --reset-edid <file> [/q]` | EDID installer, Reset |
| `ResolutionHub.exe --self-test` | Built-in checks, exit code 0 = pass |

A copy renamed to `restart*.exe` or `reset-all*.exe` behaves like that tool, so recovery from safe mode still works the CRU way.

## Build from source

Needs Visual Studio 2022 Build Tools (C++ workload, Windows 11 SDK), CMake and Ninja.

```powershell
.\modern\build.cmd
```

Output: `modern\build\ResolutionHub.exe`.

| Path | Contents |
|---|---|
| `CRU/` | Original CRU 1.5.3 source by ToastyX. The EDID model compiles unchanged, with two additions in `DisplayClass` (snapshots, raw EDID access) |
| `SRE/` | Original SRE 1.0 model by ToastyX, compiled unchanged |
| `restart/`, `reset-all/`, `edid-installer/` | Original helper tools by ToastyX, compiled inside namespaces |
| `modern/src/` | ResolutionHub interface: window host, themes, editors, workspaces, live display info |
| `modern/third_party/imgui/` | Dear ImGui 1.91.9 (MIT) |

Settings and profiles live in `%APPDATA%\ResolutionHub`.

## License

GNU General Public License v3 or later, the license of CRU and SRE. See [LICENSE](LICENSE).

Custom Resolution Utility and Scaled Resolution Editor Copyright (C) ToastyX. This program comes with ABSOLUTELY NO WARRANTY. A bad EDID override or driver setting can leave a display blank until it is reverted. Save and restart reverts on its own, and Reset all from safe mode removes every monitor override.
