#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
"$ROOT/script/build.sh"
"$ROOT/script/package.sh"
open "${RME_BUILD_DIR:-$HOME/Library/Caches/RMEChannelRouter/Build}/RME Channel Router.app"
