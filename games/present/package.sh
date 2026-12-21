#!/usr/bin/env bash
set -euo pipefail
[[ $# == 2 ]] || { echo "usage: bash games/present/package.sh PS5_Vulkan NEW_OUTPUT_DIR" >&2; exit 2; }
tools=$(cd "$(dirname "$0")/../../tests/ps5" && pwd)
mkdir -- "$2"
bash "$tools/link.sh" "$1" --present "$2/link"
bash "$tools/stage.sh" "$1" "$2/link" --present "$2/stage"
bash "$tools/image.sh" "$2/stage" --present
