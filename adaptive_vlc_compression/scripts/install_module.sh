#!/usr/bin/env bash
# Copy the lifod ns-3 module (and the shared core sources) into the ns-3 tree.
# Re-run after every edit to core/ or ns3-module/.
set -euo pipefail

NS3_DIR="${NS3_DIR:-/opt/ns3}"
SRC="${SRC:-/workspace}"
DST="$NS3_DIR/src/lifod"

mkdir -p "$DST"
rsync -a --delete "$SRC/ns3-module/lifod/" "$DST/"
# Flat copy: core files are part of the module so one codebase serves both builds.
cp "$SRC"/core/lifod-*.h "$SRC"/core/lifod-*.cc "$DST/model/"
echo "installed lifod module into $DST"
