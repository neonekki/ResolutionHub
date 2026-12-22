<div align="center">

<img src="modern/res/icon-256.png" width="96" height="96" alt="ResolutionHub icon">

# ResolutionHub

**Custom and scaled resolutions for Windows in one exe, built on CRU and SRE by ToastyX.**

[![Latest release](https://img.shields.io/github/v/release/neonekki/ResolutionHub?style=flat-square&labelColor=444444&color=000000&label=release)](https://github.com/neonekki/ResolutionHub/releases/latest)
[![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011%20x64-000000?style=flat-square&labelColor=444444&color=000000)](#needs)
[![License: GPLv3](https://img.shields.io/badge/license-GPLv3-000000?style=flat-square&labelColor=444444&color=000000)](LICENSE)

[Download](#download) · [Features](#features) · [Build](#build-from-source) · [Report a problem](https://github.com/neonekki/ResolutionHub/issues)

<img src="docs/screenshot.png" width="900" alt="ResolutionHub home page in the OLED theme">

</div>

## Download

1. Get **`ResolutionHub.exe`** from the [latest release](https://github.com/neonekki/ResolutionHub/releases/latest).
2. Run it. It is one file of about 2 MB. There is nothing to extract or install.

It asks for administrator rights, like CRU.

## Needs

| What | Why | Link |
|---|---|---|
| Windows 10 or 11, x64 | The app is 64-bit | |
| Administrator rights | Monitor overrides are stored in the system part of the registry | |

Nothing else. No runtime and no DLLs, so there is nothing to download first and no popup about missing parts.

## Features

- **Everything from CRU 1.5.3 and SRE 1.0**: detailed and standard resolutions, extension blocks (CTA-861, DisplayID), HDR, FreeSync, HDMI data, import, export (including the standalone EDID installer `.exe`), copy, paste, delete, reset, driver restart and reset all.
- **Auto-revert**: save and restart goes back to the old settings after 15 seconds unless you press Keep.
- **Undo and redo** per monitor and per GPU.
- **Live display info**: mode, refresh rate, bit depth, HDR, GPU and VRR range per display.
- **Profiles**: named profiles per monitor and per GPU.
- **Timing help**: edited timings show which preset they match and stay editable. One click sets the monitor's max refresh rate.
- **Aspect ratio helper** with common ratios and a custom ratio, in both workspaces.
- **Scaled resolutions**: quick-add buttons for common ones, with a preview of stretched or letterboxed output.
- **Advanced monitor tools**: raw EDID hex view with diff, EDID installer page, and a timing preview with an HDMI and DisplayPort bandwidth check.
- **Themes**: System, Light, Dark and OLED. System follows Windows and picks OLED when the taskbar is black. Optional Mica backdrop in Light and Dark, optional animated background in OLED.
- **Nothing in the background**: no tray icon, no service, no startup entry.

<details>
<summary>Compared with CRU and SRE</summary>

<br>

| | CRU + SRE | ResolutionHub |
|---|---|---|
| Programs | CRU, SRE, restart, restart64, reset-all, EDID installer | One `ResolutionHub.exe` |
| Interface | Classic Win32 dialogs, fixed size, no DPI scaling | Resizable, DPI aware, light, dark and OLED themes, custom title bar |
| Safety net | Restart the driver yourself, no auto-revert | Save and restart reverts after 15 s unless you press Keep |
| Undo | None | `Ctrl+Z` and `Ctrl+Y` per monitor and per GPU |
| Display info | None | Live mode, refresh, bit depth, HDR, GPU and VRR range per display |
| Timing presets | Picking one changes the numbers | Edited timings show which preset they match and stay editable |
| Refresh rate | New resolutions start at 60 Hz | One click sets the monitor's max refresh |
| Aspect ratios | Manual math | Helper with common ratios and a custom ratio, in both workspaces |
| Profiles | Export files by hand | Named profiles per monitor and per GPU |

</details>

## How to use

1. Open **Monitors** to edit a display, or **Scaled resolutions** to add resolutions the GPU scales.
2. Make your changes.
3. Press **OK**. It saves, restarts the graphics driver and starts the countdown. The screens go black for a few seconds.
4. Press **Keep changes** if the picture is right. If you do nothing, the old settings come back.

| Page | Replaces | What you edit |
|---|---|---|
| Home | | Live info for every display, both workspaces, and quick actions: Restart driver, Reset all, Settings |
| Monitors `CRU` | Custom Resolution Utility 1.5.3 | Each monitor's EDID override |
| Scaled resolutions `SRE` | Scaled Resolution Editor 1.0 | The resolutions the AMD or NVIDIA driver scales to your native panel |

The bottom bar keeps CRU's familiar actions: Restart driver, Reset all, Cancel, Apply and OK. Hover a button to see its CRU name. **Apply** saves without a driver restart. Disconnected monitors are hidden until you turn on **Show disconnected**. Editors open as centered dialogs, like in CRU.

## Good to know

> [!WARNING]
> **A bad EDID override or driver setting can leave a display blank until it is reverted.** Save and restart reverts on its own. **Reset all** from safe mode removes every monitor override.

- The auto-revert time is 15 seconds. You can set 5 to 120 seconds in Settings.
- Scaled resolutions work with AMD and NVIDIA drivers.
- The update check against GitHub releases is off until you turn it on in Settings.
- **To undo**: **Reset all** removes the monitor overrides of every display. It does not touch scaled resolutions. For those, use **Default** on the Scaled resolutions page to go back to the driver's own list, then save.
- **To remove**: undo your changes as above, then delete `ResolutionHub.exe` and `%APPDATA%\ResolutionHub`. Settings and profiles live in that folder.

## Keyboard and command line

| Key | Action |
|---|---|
| `Ctrl+Z`, `Ctrl+Y` or `Ctrl+Shift+Z` | Undo, redo |
| `Ctrl+S` | Save, like **Apply** |
| `Enter`, `Esc` | OK, Cancel in an editor. `Ctrl+Enter` for OK while you type in a field |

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

<details>
<summary>What is in the source</summary>

<br>

| Path | Contents |
|---|---|
| `CRU/` | Original CRU 1.5.3 source by ToastyX. The EDID model compiles unchanged, with two additions in `DisplayClass` (snapshots, raw EDID access) |
| `SRE/` | Original SRE 1.0 model by ToastyX, compiled unchanged |
| `restart/`, `reset-all/`, `edid-installer/` | Original helper tools by ToastyX, compiled inside namespaces |
| `modern/src/` | ResolutionHub interface: window host, themes, editors, workspaces, live display info |
| `modern/third_party/imgui/` | Dear ImGui 1.91.9 (MIT) |

</details>

## Credits and license

**Built on the work of ToastyX.** ResolutionHub uses the code of [Custom Resolution Utility (CRU)](https://www.monitortests.com/forum/Thread-Custom-Resolution-Utility-CRU) and [Scaled Resolution Editor (SRE)](https://www.monitortests.com/forum/Thread-Scaled-Resolution-Editor-SRE) by ToastyX, under the GNU GPL v3. All EDID, driver restart, reset and scaled resolution logic comes from ToastyX's programs. ResolutionHub is an unofficial app. ToastyX does not make or support it.

The interface uses [Dear ImGui](https://github.com/ocornut/imgui) (MIT).

GNU General Public License v3 or later, the license of CRU and SRE. See [LICENSE](LICENSE).

Custom Resolution Utility and Scaled Resolution Editor Copyright (C) ToastyX. This program comes with ABSOLUTELY NO WARRANTY.

---

More by neonekki: [FlipModel](https://github.com/neonekki/FlipModelSwitcher) · [SwiftRes](https://github.com/neonekki/SwiftRes) · [OpenNVRAM Editor](https://github.com/neonekki/OpenNvramEditor)
