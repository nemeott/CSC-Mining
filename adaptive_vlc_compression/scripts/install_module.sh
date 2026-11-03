#!/usr/bin/env bash
# Copy the lifod ns-3 module (and the shared core sources) into the ns-3 tree.
# Re-run after every edit to core/ or ns3-module/.
set -euo pipefail

NS3_DIR="${NS3_DIR:-/opt/ns3}"
SRC="${SRC:-/workspace}"
DST="$NS3_DIR/src/lifod"
VLC_SRC="${VLC_SRC:-/opt/vlc-src}"
VLC_DST="$NS3_DIR/src/vlcnew"

mkdir -p "$DST"
rsync -a --delete "$SRC/ns3-module/lifod/" "$DST/"
# Flat copy: core files are part of the module so one codebase serves both builds.
cp "$SRC"/core/lifod-*.h "$SRC"/core/lifod-*.cc "$DST/model/"

if [[ ! -f "$VLC_SRC/wscript" ]]; then
    echo "VLC module sources not found at $VLC_SRC" >&2
    exit 1
fi

mkdir -p "$VLC_DST"
rsync -a --delete "$VLC_SRC/model/" "$VLC_DST/model/"
rsync -a --delete "$VLC_SRC/helper/" "$VLC_DST/helper/"
rsync -a --delete "$VLC_SRC/test/" "$VLC_DST/test/"
cp "$SRC/ns3-module/vlcnew/CMakeLists.txt" "$VLC_DST/CMakeLists.txt"
echo "installed lifod module into $DST and Aldalbahias/VLC into $VLC_DST"
