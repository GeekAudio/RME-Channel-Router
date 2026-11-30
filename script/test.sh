#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
BUILD_ROOT="${RME_BUILD_DIR:-$HOME/Library/Caches/RMEChannelRouter/Build}"
mkdir -p "$BUILD_ROOT"
CXX=(xcrun clang++ -std=c++20 -O1 -g -fblocks -Wall -Wextra -Wno-unused-parameter)
"${CXX[@]}" Tests/DriverTests.cpp Shared/BridgeConnection.cpp -framework CoreFoundation -framework CoreAudio -pthread -o "$BUILD_ROOT/driver-tests"
"$BUILD_ROOT/driver-tests"
"${CXX[@]}" -DRME_IPC_TESTING Engine/BridgeService.cpp -framework CoreFoundation -framework SystemConfiguration -framework Security -o "$BUILD_ROOT/ipc-test-service"
"${CXX[@]}" Tests/IPCTests.cpp Shared/BridgeConnection.cpp -o "$BUILD_ROOT/ipc-tests"
TEST_DIR="$(mktemp -d /private/tmp/rme-ipc-test.XXXXXX)"
SERVICE="com.geekaudio.RMEChannelRouter.IPCTest.$$"
DOMAIN="gui/$(id -u)"
cleanup(){
    launchctl bootout "$DOMAIN/$SERVICE" >/dev/null 2>&1 || true
    python3 - "$TEST_DIR" <<'PYCLEAN'
from pathlib import Path
import shutil,sys
p=Path(sys.argv[1])
if p.parent==Path('/private/tmp') and p.name.startswith('rme-ipc-test.'):
 shutil.rmtree(p,ignore_errors=True)
PYCLEAN
}
trap cleanup EXIT
python3 - "$TEST_DIR/test.plist" "$BUILD_ROOT/ipc-test-service" "$SERVICE" <<'PY'
import plistlib,sys
with open(sys.argv[1],'wb') as f:plistlib.dump({'Label':sys.argv[3],'ProgramArguments':[sys.argv[2],sys.argv[3]],'MachServices':{sys.argv[3]:True}},f)
PY
launchctl bootstrap "$DOMAIN" "$TEST_DIR/test.plist"
"$BUILD_ROOT/ipc-tests" "$SERVICE"
