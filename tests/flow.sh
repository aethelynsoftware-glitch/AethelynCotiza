#!/usr/bin/env bash
set -euo pipefail
export QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME=generic QT_STYLE_OVERRIDE=Fusion
export QT_FORCE_STDERR_LOGGING=1
if [[ -n "${COTIZA_ARTIFACTS:-}" ]]; then
    mkdir -p "$COTIZA_ARTIFACTS"
    export FLOW_DIR
    FLOW_DIR=$(mktemp -d "$COTIZA_ARTIFACTS/run-XXXXXXXX")
    echo "$FLOW_DIR"
else
    export FLOW_DIR
    FLOW_DIR=$(mktemp -d)
    trap 'rm -rf -- "$FLOW_DIR"' EXIT
fi
export XDG_CONFIG_HOME="$FLOW_DIR/config" XDG_CACHE_HOME="$FLOW_DIR/cache"
FLOW_PHASE=create "$1" --data-dir "$FLOW_DIR"
FLOW_PHASE=reopen "$1" --data-dir "$FLOW_DIR"
FLOW_PHASE=demo "$1" --data-dir "$FLOW_DIR" --demo
