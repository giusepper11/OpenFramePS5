#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Explicit inventory. Do not bundle generated code, shaders from the kit,
# private archives, game assets, captures or console packages.
set -euo pipefail
cd "$(dirname "$0")/.."
version=${1:?usage: bash sdk/package.sh vMAJOR.MINOR.PATCH NEW_OUTPUT}
[[ $version =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
out=$(realpath -m "${2:?provide a new output directory}")
mkdir -p "$(dirname "$out")"
mkdir "$out"
file="OpenFrame-AGC-PS5-$version-source"
git archive --format=zip --prefix="$file/" -o "$out/$file.zip" HEAD -- \
    LICENSE sdk/{README.md,build.sh,package.sh,example.c,test_agc.c,agc.c,include/openframe/agc.h} \
    docs/lsfg-integration.md games/present/{viewers.md,lsfg4.md,surface70-72.md,surface{73,74,75,76,78}.md,build_lsfg4.py} \
    games/present/{ngp_inventory.py,pq63.glsl,scene63.comp,summary.comp,tile.glsl} \
    games/present/native_graph/{COPYING,README.md,barrier_plan.h,batch.inc,contract66.h,convert55.sh,convert64.comp,embed.py,gpu_timestamp.h,memory.inc,pack65.py,resize50.py,recorder.c,recorder.h,runtime66.c,runtime66.h}
cd "$out"
sha256sum "$file.zip" > SHA256SUMS.txt
sha256sum -c SHA256SUMS.txt
