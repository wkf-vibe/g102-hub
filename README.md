# G102 Hub

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

专为 **Logitech G102 / G203 LIGHTSYNC (`046d:c092`)** 打造的原生 Linux 控制端，面向 **KDE Plasma 6 (Wayland)** 深度适配。  
A native Linux control center dedicated to the **Logitech G102 / G203 LIGHTSYNC (`046d:c092`)**, built with C++20, Qt 6 (QML), and `hidapi` for **KDE Plasma 6 (Wayland)**.

---

## 核心特性 / Features

- **纯原生 USB HID 直连（零 `ratbagd` 依赖）**  
  Direct HID++ 2.0 & LIGHTSYNC RGB communication via `hidapi-hidraw` — no external daemon required.
- **G HUB 同款双模式切换（软件实时模式 ↔ 板载内存模式）**  
  Switch seamlessly between **Software Live Mode (Host Mode)** for instant zero-flash-wear changes and **Onboard Memory Mode** to persist settings into mouse Flash.
- **灵敏度与回报率（DPI & Polling Rate）**  
  Up to 5 contiguous DPI stages (200–8000, step 50) and 125 / 250 / 500 / 1000 Hz polling rate. Automatically compacts disabled DPI slots to avoid hardware DPI-cycle firmware issues.
- **LIGHTSYNC 三区 RGB + 软件实时流光引擎**  
  - 硬件原生灯效：关闭、单色常亮、呼吸、色环循环、三区独立渐变、双向彩色波浪。  
  - 软件实时流光：自定义多色流光队列（可调流速与帧率），切回硬件模式自动停表零占用。
- **实时按键重映射与可视化宏编辑器**  
  - 软件实时模式下基于 `evdev` + `/dev/uinput` 零延迟透传移动/滚轮并即时生效改键与宏，支持 **单次执行 / 按住循环 / 开关循环** 三种宏模式，以及 DPI 狙击降速（按住降速、松开恢复）。  
  - 板载模式下可将 6 键映射与顺序宏连同 CRC16-CCITT 校验写入板载扇区。
- **KDE Plasma 原生融合与自动切换**  
  - 配色自动跟随 KDE Breeze 明暗主题与系统强调色，居中深色展示台实时渲染 G102 俯视图与三区光带。  
  - 支持 KDE 系统托盘快捷切换、开机自启，并通过配套轻量 **KWin 6 脚本 + D-Bus** 零轮询监听活跃窗口自动切换预设。

---

## 依赖 / Dependencies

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

## 构建与安装 / Build & Install

### 方式一：一键脚本安装（推荐，自动配置 udev 权限与 KWin 6 脚本）
```bash
git clone https://github.com/wkf-vibe/g102-hub.git
cd g102-hub
./packaging/install.sh
```
安装完成后可直接在应用启动器打开 **G102 Hub**，或运行 `~/.local/bin/g102-hub`。

卸载用户侧文件：
```bash
./packaging/uninstall.sh
```

### 方式二：Arch Linux `PKGBUILD`
```bash
cd packaging
makepkg -si
```

### 手动编译与单元测试
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

### 命令行只读探测工具
```bash
./build/g102-probe
```

---

## 权限说明 / Permissions (`udev`)

为了免 root 访问 G102 的 `hidraw`、`evdev`（用于软件实时改键/宏）及 `/dev/uinput`，项目提供 [packaging/70-g102-hub.rules](packaging/70-g102-hub.rules)（规则序号 `< 73` 以确保 systemd `73-seat-late.rules` 正确应用 `uaccess` ACL）。`install.sh` 会通过 Polkit 自动完成安装。

---

## 致谢 / Acknowledgements

本项目在 HID++ 2.0 与 G102/G203 LIGHTSYNC 协议研究过程中参考了以下优秀开源社区项目的协议文档与逆向成果：
- [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB) — G203 LIGHTSYNC (`0x8071` / `0x8081`) RGB 协议参考
- [libratbag](https://github.com/libratbag/libratbag) — Logitech HID++ 2.0 与 `0x8100` 板载配置结构参考

---

## 许可证与免责声明 / License & Disclaimer

本项目基于 [MIT License](LICENSE) 开源，Copyright © 2026-2027 wuko233。

> 本项目为非官方社区开源软件，与 Logitech（罗技）没有任何隶属、赞助或授权关系。Logitech、G102、G203、LIGHTSYNC 及 G HUB 均为 Logitech 的注册商标。
