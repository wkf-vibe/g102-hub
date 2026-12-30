#!/usr/bin/env bash
set -euo pipefail

rm -f "$HOME/.local/bin/g102-hub" "$HOME/.local/bin/g102-probe"
rm -f "$HOME/.local/share/applications/g102-hub.desktop"
rm -f "$HOME/.config/autostart/g102-hub.desktop"
rm -rf "$HOME/.local/share/kwin/scripts/g102hub-window-watcher"

if command -v kwriteconfig6 >/dev/null 2>&1; then
    kwriteconfig6 --file kwinrc --group Plugins --key g102hub-window-watcherEnabled false
    if command -v qdbus6 >/dev/null 2>&1; then
        qdbus6 org.kde.KWin /KWin reconfigure || true
    fi
fi

echo "已卸载 G102 Hub 用户侧文件（配置保留在 ~/.config/g102-hub/profiles.json）。"
echo "如需移除 udev 规则，请执行：pkexec rm -f /etc/udev/rules.d/70-g102-hub.rules"
