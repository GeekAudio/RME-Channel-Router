#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
BUILD_ROOT="${RME_BUILD_DIR:-$HOME/Library/Caches/RMEChannelRouter/Build}"
APP="$BUILD_ROOT/RME Channel Router.app"
DRIVER="$BUILD_ROOT/RMEChannelRouter.driver"
VERSION="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' Resources/App-Info.plist)"
STAGE="$(mktemp -d "$BUILD_ROOT/package.XXXXXX")"
cleanup(){
    python3 - "$STAGE" "$BUILD_ROOT" <<'PYCLEAN'
from pathlib import Path
import shutil,sys
p,base=Path(sys.argv[1]),Path(sys.argv[2])
if p.parent==base and p.name.startswith('package.'):
 shutil.rmtree(p,ignore_errors=True)
PYCLEAN
}
trap cleanup EXIT
mkdir -p dist "$STAGE/driver/Library/Audio/Plug-Ins/HAL" "$STAGE/driver/Library/PrivilegedHelperTools" "$STAGE/driver/Library/LaunchDaemons"
ditto "$DRIVER" "$STAGE/driver/Library/Audio/Plug-Ins/HAL/RMEChannelRouter.driver"
cp -X "$BUILD_ROOT/com.geekaudio.RMEChannelRouter.Bridge" "$STAGE/driver/Library/PrivilegedHelperTools/"
cp -X Resources/com.geekaudio.RMEChannelRouter.Bridge.plist "$STAGE/driver/Library/LaunchDaemons/"
pkgbuild --analyze --root "$STAGE/driver" "$STAGE/driver-components.plist"
python3 - "$STAGE/driver-components.plist" <<'PYINNER'
import plistlib,sys
p=sys.argv[1]
with open(p,'rb') as f:items=plistlib.load(f)
for item in items:
 item['BundleIsRelocatable']=False
 item['BundleOverwriteAction']='upgrade'
with open(p,'wb') as f:plistlib.dump(items,f)
PYINNER
pkgbuild --root "$STAGE/driver" --component-plist "$STAGE/driver-components.plist" --identifier com.geekaudio.RMEChannelRouter.DriverPackage --version "$VERSION" --install-location / --ownership recommended --scripts Resources/InstallerScripts "$BUILD_ROOT/RME Channel Router Driver.pkg"
cp -X "$BUILD_ROOT/RME Channel Router Driver.pkg" "$APP/Contents/Resources/"
xattr -cr "$APP"
codesign --force --sign - "$APP"
codesign --verify --strict --deep "$APP"
mkdir -p "$STAGE/full/Applications"
ditto "$STAGE/driver" "$STAGE/full"
ditto "$APP" "$STAGE/full/Applications/RME Channel Router.app"
# Explicit component metadata avoids Installer relocating an unrelated development copy.
pkgbuild --analyze --root "$STAGE/full" "$STAGE/components.plist"
python3 - "$STAGE/components.plist" <<'PY'
import plistlib,sys
p=sys.argv[1]
with open(p,'rb') as f:items=plistlib.load(f)
for item in items:
 item['BundleIsRelocatable']=False
 item['BundleOverwriteAction']='upgrade'
with open(p,'wb') as f:plistlib.dump(items,f)
PY
pkgbuild --root "$STAGE/full" --component-plist "$STAGE/components.plist" --identifier com.geekaudio.RMEChannelRouter --version "$VERSION" --install-location / --ownership recommended --scripts Resources/InstallerScripts "$ROOT/dist/RME-Channel-Router-$VERSION.pkg"
cp -X "$ROOT/dist/RME-Channel-Router-$VERSION.pkg" "$BUILD_ROOT/RME-Channel-Router-$VERSION.pkg"
ditto -c -k --sequesterRsrc --keepParent "$APP" "$ROOT/dist/RME-Channel-Router-App-$VERSION.zip"
cp -X script/uninstall.command "$ROOT/dist/卸载 RME Channel Router.command"
chmod +x "$ROOT/dist/卸载 RME Channel Router.command"
shasum -a 256 dist/*.pkg dist/*.zip > dist/SHA256SUMS.txt
