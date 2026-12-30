#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"

echo "==> [1/4] 编译 G102 Hub (Release)..."
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR"
ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "==> [2/4] 安装可执行文件与桌面入口..."
install -Dm755 "$BUILD_DIR/g102-hub" "$HOME/.local/bin/g102-hub"
install -Dm755 "$BUILD_DIR/g102-probe" "$HOME/.local/bin/g102-probe"
install -Dm644 "$ROOT_DIR/packaging/g102-hub.desktop" "$HOME/.local/share/applications/g102-hub.desktop"
sed -i "s|^Exec=g102-hub|Exec=$HOME/.local/bin/g102-hub|" "$HOME/.local/share/applications/g102-hub.desktop"

echo "==> [3/4] 安装并启用 KDE Plasma 6 KWin 活跃窗口监听脚本..."
KWIN_DEST="$HOME/.local/share/kwin/scripts/g102hub-window-watcher"
mkdir -p "$KWIN_DEST/contents/code"
install -Dm644 "$ROOT_DIR/kwin-script/metadata.json" "$KWIN_DEST/metadata.json"
install -Dm644 "$ROOT_DIR/kwin-script/contents/code/main.js" "$KWIN_DEST/contents/code/main.js"

if command -v kwriteconfig6 >/dev/null 2>&1; then
    kwriteconfig6 --file kwinrc --group Plugins --key g102hub-window-watcherEnabled true
    if command -v qdbus6 >/dev/null 2>&1; then
        qdbus6 org.kde.KWin /KWin reconfigure || true
    fi
fi

echo "==> [4/4] 检查 udev 权限规则 (/etc/udev/rules.d/70-g102-hub.rules)..."
if [ ! -f /etc/udev/rules.d/70-g102-hub.rules ] || ! cmp -s "$ROOT_DIR/packaging/70-g102-hub.rules" /etc/udev/rules.d/70-g102-hub.rules; then
    pkexec sh -c "install -Dm644 '$ROOT_DIR/packaging/70-g102-hub.rules' /etc/udev/rules.d/70-g102-hub.rules && udevadm control --reload-rules && udevadm trigger --action=change --subsystem-match=hidraw && udevadm trigger --action=change --subsystem-match=input && udevadm trigger --action=change --subsystem-match=misc"
else
    echo "    udev 规则已是最新，跳过。"
fi

echo "==> 安装完成！你可以直接运行: $HOME/.local/bin/g102-hub"
