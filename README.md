# G102 Hub

[![CI](https://github.com/wkf-vibe/g102-hub/actions/workflows/ci.yml/badge.svg)](https://github.com/wkf-vibe/g102-hub/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

**English** | [简体中文](README.zh_CN.md)

A native Linux control center dedicated to the **Logitech G102 / G203 LIGHTSYNC (`046d:c092`)**, built with C++20, Qt 6 (QML), and `hidapi` for **KDE Plasma 6 (Wayland)**.

---

## Features

- **Native USB HID Direct Access (Zero `ratbagd` Dependency)**  
  Communicates directly with the mouse over HID++ 2.0 and LIGHTSYNC RGB (`hidapi-hidraw`) without any external background daemon.
- **G HUB-Style Dual Mode Switch (Software Live Mode ↔ Onboard Memory Mode)**  
  Switch between **Software Live Mode (Host Mode)** for instant zero-flash-wear adjustments and **Onboard Memory Mode** to persist profiles directly into mouse Flash.
- **Sensitivity & Polling Rate**  
  Up to 5 contiguous DPI stages (200–8000, step 50) and 125 / 250 / 500 / 1000 Hz polling rates. Automatically compacts disabled DPI slots to prevent hardware DPI-cycle firmware issues.
- **LIGHTSYNC 3-Zone RGB + Software Real-Time Flow Engine**  
  - Hardware modes: Off, Solid, Breathing, Color Cycle, 3-Zone Independent Blend, and Bidirectional Color Wave.  
  - Software flow mode: Custom multi-color flow palette with configurable speed and FPS; automatically stops with zero CPU overhead when switching back to hardware modes.
- **Live Button Remapping & Visual Macro Editor**  
  - In Software Live Mode, uses Linux `evdev` + `/dev/uinput` for microsecond motion/scroll passthrough and instant key/macro remapping with **Play Once / Repeat While Held / Toggle Repeat** macro modes, plus hold-to-lower **DPI Shift**.  
  - In Onboard Memory Mode, writes 6-button mappings and sequential macros with CRC16-CCITT verification to onboard sectors.
- **Native KDE Plasma Integration & Auto-Switching**  
  - Automatically adapts to KDE Breeze light/dark themes and system accent colors, paired with a high-contrast dark showcase canvas rendering live 3-zone lighting and interactive button highlights.  
  - Includes a KDE system tray menu, autostart toggle, and a lightweight **KWin 6 script + D-Bus** service for zero-polling active-window profile auto-switching on Wayland.

---

## Dependencies

- C++20 compiler (`g++` / `clang++`), `cmake >= 3.24`, `ninja`, `pkgconf`
- `qt6-base`, `qt6-declarative` (Qt 6.5+)
- `hidapi` (`hidapi-hidraw`)

**Arch Linux:**
```bash
sudo pacman -S --needed cmake ninja pkgconf qt6-base qt6-declarative hidapi
```

**Debian / Ubuntu:**
```bash
sudo apt install cmake ninja-build pkg-config qt6-base-dev qt6-declarative-dev libhidapi-dev
```

**Fedora:**
```bash
sudo dnf install cmake ninja-build pkgconf-pkg-config qt6-qtbase-devel qt6-qtdeclarative-devel hidapi-devel
```

---

## Build & Install

### Option 1: One-Click Install Script (Recommended)
Builds Release binaries, runs unit tests, installs the desktop entry, enables the KWin 6 window-watcher script, and installs `udev` rules via Polkit:

```bash
git clone https://github.com/wkf-vibe/g102-hub.git
cd g102-hub
./packaging/install.sh
```

Launch **G102 Hub** from your application menu or run `~/.local/bin/g102-hub`.

To uninstall user files:
```bash
./packaging/uninstall.sh
```

### Option 2: Arch Linux `PKGBUILD`
```bash
cd packaging
makepkg -si
```

### Manual Build & Unit Tests
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

### Read-Only Hardware Diagnostic CLI
```bash
./build/g102-probe
```

---

## Permissions (`udev`)

To allow non-root access to the G102 `hidraw` interface, `evdev` mouse event node (for live remapping/macros), and `/dev/uinput`, this project ships [packaging/70-g102-hub.rules](packaging/70-g102-hub.rules) (numbered `< 73` so systemd's `73-seat-late.rules` applies `TAG+="uaccess"` ACLs). `install.sh` installs and reloads this rule automatically.

---

## Acknowledgements

Protocol research for HID++ 2.0 and G102/G203 LIGHTSYNC lighting referenced documentation and reverse-engineering work from the following open-source communities:
- [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB) — G203 LIGHTSYNC (`0x8071` / `0x8081`) RGB protocol reference
- [libratbag](https://github.com/libratbag/libratbag) — Logitech HID++ 2.0 and `0x8100` onboard profile structure reference

---

## License & Disclaimer

Released under the [MIT License](LICENSE). Copyright © 2026-2027 wuko233.

> This is an unofficial community open-source project and is not affiliated with, endorsed by, or sponsored by Logitech. Logitech, G102, G203, LIGHTSYNC, and G HUB are registered trademarks of Logitech.
