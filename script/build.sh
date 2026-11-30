#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
BUILD_ROOT="${RME_BUILD_DIR:-$HOME/Library/Caches/RMEChannelRouter/Build}"
mkdir -p "$BUILD_ROOT" dist
SDK="$(xcrun --sdk macosx --show-sdk-path)"
ARCHS=(x86_64 arm64)
if [[ -n "${RME_BUILD_ARCH:-}" ]]; then ARCHS=("$RME_BUILD_ARCH"); fi
DRIVER="$BUILD_ROOT/RMEChannelRouter.driver"
APP="$BUILD_ROOT/RME Channel Router.app"
mkdir -p "$DRIVER/Contents/MacOS" "$APP/Contents/MacOS" "$APP/Contents/Resources"
for arch in "${ARCHS[@]}"; do
    slice="$BUILD_ROOT/$arch"
    mkdir -p "$slice"
    target="$arch-apple-macos14.2"
    CXX=(xcrun clang++ -std=c++20 -O2 -fblocks -Wall -Wextra -Wno-unused-parameter -isysroot "$SDK" -target "$target")
    "${CXX[@]}" -c Shared/BridgeConnection.cpp -o "$slice/BridgeConnection.o"
    "${CXX[@]}" -fvisibility=hidden -bundle Driver/RouterDriver.cpp "$slice/BridgeConnection.o" -framework CoreFoundation -framework CoreAudio -o "$slice/driver"
    "${CXX[@]}" Engine/BridgeService.cpp -framework CoreFoundation -framework SystemConfiguration -framework Security -o "$slice/service"
    "${CXX[@]}" -fobjc-arc -c Engine/RouterEngine.mm -o "$slice/RouterEngine.o"
    "${CXX[@]}" -fobjc-arc Tests/Probe.mm "$slice/RouterEngine.o" "$slice/BridgeConnection.o" -framework Foundation -framework AppKit -framework CoreAudio -o "$slice/probe"
    xcrun swiftc -O -swift-version 6 -target "$target" -sdk "$SDK" \
        -import-objc-header Engine/RouterEngine.h \
        App/App/*.swift App/Views/*.swift App/Models/*.swift App/Stores/*.swift App/Services/*.swift \
        "$slice/RouterEngine.o" "$slice/BridgeConnection.o" -lc++ \
        -framework SwiftUI -framework Foundation -framework AppKit -framework CoreAudio -framework AVFoundation -framework ServiceManagement \
        -o "$slice/app"
done
assemble() {
    local inputs=()
    for arch in "${ARCHS[@]}"; do inputs+=("$BUILD_ROOT/$arch/$1"); done
    xcrun lipo -create "${inputs[@]}" -output "$2"
}
assemble app "$APP/Contents/MacOS/RMEChannelRouter"
assemble driver "$DRIVER/Contents/MacOS/RMEChannelRouter"
assemble service "$BUILD_ROOT/com.geekaudio.RMEChannelRouter.Bridge"
assemble probe "$BUILD_ROOT/rme-probe"
cp Resources/Driver-Info.plist "$DRIVER/Contents/Info.plist"
cp Resources/App-Info.plist "$APP/Contents/Info.plist"
ICON_SOURCE="Resources/Branding/RouterIcon.png"
if [ -f "$ICON_SOURCE" ]; then
    if [ ! -f "$BUILD_ROOT/AppIcon.icns" ] || [ script/make_icon.swift -nt "$BUILD_ROOT/AppIcon.icns" ] || [ "$ICON_SOURCE" -nt "$BUILD_ROOT/AppIcon.icns" ]; then
        xcrun swift script/make_icon.swift "$BUILD_ROOT/AppIcon.iconset" "$ROOT/$ICON_SOURCE"
        iconutil -c icns "$BUILD_ROOT/AppIcon.iconset" -o "$BUILD_ROOT/AppIcon.icns"
    fi
    cp "$BUILD_ROOT/AppIcon.icns" "$APP/Contents/Resources/AppIcon.icns"
else
    cp Resources/Branding/AppIcon.icns "$APP/Contents/Resources/AppIcon.icns"
fi
printf 'APPL????' > "$APP/Contents/PkgInfo"
xattr -cr "$APP" "$DRIVER"
codesign --force --sign - "$DRIVER"
codesign --force --sign - "$BUILD_ROOT/com.geekaudio.RMEChannelRouter.Bridge"
codesign --force --sign - "$APP"
printf '%s\n' "Built $APP" "Built $DRIVER"
