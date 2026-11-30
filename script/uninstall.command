#!/bin/bash
set -euo pipefail
if [ "$(id -u)" -ne 0 ]; then exec sudo /bin/bash "$0" "$@"; fi
SERVICE='com.geekaudio.RMEChannelRouter.Bridge'
BACKUP="/Users/Shared/RMEChannelRouter-Uninstalled-$(date +%Y%m%d-%H%M%S)"
launchctl bootout "system/$SERVICE" >/dev/null 2>&1 || true
mkdir -p "$BACKUP"
for target in '/Library/Audio/Plug-Ins/HAL/RMEChannelRouter.driver' '/Library/PrivilegedHelperTools/com.geekaudio.RMEChannelRouter.Bridge' '/Library/LaunchDaemons/com.geekaudio.RMEChannelRouter.Bridge.plist' '/Applications/RME Channel Router.app'; do
    if [ -e "$target" ] || [ -L "$target" ]; then mv "$target" "$BACKUP/$(basename "$target")"; fi
done
printf '\n已移出 RME Channel Router，原 RME 驱动和 TotalMix 配置保留。\n备份位置：%s\n请退出 Router App 并重启 macOS。\n' "$BACKUP"
