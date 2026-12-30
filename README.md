# G102 Hub

专为 **Logitech G102 / G203 LIGHTSYNC (`046d:c092`)** 打造的 Linux 原生控制端，面向 **Arch Linux + KDE Plasma 6 (Wayland)** 深度适配。

## 特性

- **纯原生 USB HID 直连**：基于 `hidapi-hidraw` 直接与 G102 LIGHTSYNC 通信（HID++ 2.0 + Lightsync 三区 RGB），零 `ratbagd` 依赖。
- **灵敏度与回报率**：多档 DPI（200–8000，最多 5 档）与回报率（125 / 250 / 500 / 1000 Hz）板载写入，自动紧缩非末尾禁用槽位，避免固件切换异常。
- **Lightsync 三区 RGB**：
  - 硬件原生模式：关闭、单色常亮、呼吸、色环、三区独立渐变、双向彩色波浪。
  - 软件实时帧引擎：自定义多色流光队列，后台低频平滑刷帧，切回硬件模式零占用。
- **6 键板载重映射 & 可视化宏编辑器**：支持鼠标键、键盘单键/组合键、媒体键、DPI 功能键及板载顺序宏，直接写入鼠标板载内存执行。
- **KDE 原生融合体验**：C++20 + Qt 6 (QML)，布局仿 G HUB（居中交互式 G102 俯视图 + 实时光带预览），配色自适应 KDE Breeze 明暗主题与系统强调色。
- **托盘常驻 & 活跃窗口自动切换**：支持系统托盘快捷切预设、开机自启，并通过配套轻量 KWin 6 脚本 + D-Bus 实现 Wayland 下的应用/游戏窗口自动切换预设。

## 构建

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## 安装与权限

```bash
./packaging/install.sh
```

或使用 Arch `PKGBUILD` 构建系统包：

```bash
cd packaging && makepkg -si
```
