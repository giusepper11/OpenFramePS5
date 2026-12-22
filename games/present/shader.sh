#!/usr/bin/env bash
set -euo pipefail
passes=(blend orbit coast)
flags=()
if [[ ${2:-} == --linear-source ]]; then flags=(-DLAB_LINEAR_SOURCE); fi
if [[ ${2:-} == --viewer ]]; then passes=(blend); flags=(-DLAB_VIEWER); fi
if [[ ${OF_LOAD49:-0} == 1 && ${2:-} == --viewer ]]; then passes+=(load49); fi
if [[ -n ${OF_NGP_KIT:-} && ${2:-} == --viewer ]]; then
    packs=()
    if [[ -n ${OF_HDR_PACKS:-} ]]; then
        [[ ${OF_SURFACE14:-0} == 1 && ${OF_SURFACE16:-0} == 0 ]] || exit 2
        packs=(--hdr-experiment "$OF_HDR_PACKS")
        flags+=(-DLAB_HDR_EXPERIMENT)
        if [[ ${OF_SURFACE63:-0} == 1 ]]; then
            flags+=(-DLAB_HDR63)
            passes+=(scene63)
        fi
    elif [[ ${OF_SURFACE14:-0} == 1 ]]; then
        for flow in 33 25; do
            packs+=("$1/flow$flow.ngp")
            python3 -I "$OF_NGP_KIT/tools/ngpack.py" "$OF_NGP_KIT/data/pack_3840x2160_f$flow.txt" \
                "$OF_NGP_KIT/work/ngs" "$1/flow$flow.ngp"
        done
    fi
    python3 -I "$(dirname "$0")/ngp_inventory.py" "$OF_NGP_KIT" "$1/ngp_private.h" "${packs[@]}"
    passes+=(ngp_input ngp_output ngp_tiled summary)
    if [[ ${OF_GRAPH50:-0} == 1 ]]; then
        passes+=(ngp_input1080 ngp_input1440 ngp_tiled1080 ngp_tiled1440)
    fi
    if [[ ${OF_SURFACE31:-0} == 1 ]]; then passes+=(uhd_fixture); fi
    if [[ ${OF_SURFACE28:-0} == 1 ]]; then passes+=(occlusion reveal refine); fi
    if [[ ${OF_SURFACE25:-0} == 1 ]]; then passes+=(resize); fi
fi
for pass in "${passes[@]}"; do
    source=$pass
    options=()
    if [[ $pass == uhd_fixture ]]; then source=ngp_input; options=(-DUHD_FIXTURE); fi
    if [[ $pass == ngp_tiled ]]; then source=ngp_output; options=(-DDIRECT_TILE); fi
    if [[ ${OF_AGC14:-0} == 1 && $pass == ngp_* ]]; then options+=(-DAGC_LINEAR); fi
    if [[ ${OF_AGC_TILED:-0} == 1 && $pass == ngp_* ]]; then options+=(-DAGC_TILED); fi
    case $pass in
        ngp_input1080|ngp_input1440|ngp_tiled1080|ngp_tiled1440)
            if [[ $pass == *1080 ]]; then
                options+=(-DAGC_GRAPH_W=1920 -DAGC_GRAPH_H=1080)
            else
                options+=(-DAGC_GRAPH_W=2560 -DAGC_GRAPH_H=1440)
            fi
            if [[ $pass == ngp_input* ]]; then source=ngp_input
            else source=ngp_output; options+=(-DDIRECT_TILE)
            fi ;;
    esac
    if [[ $pass == reveal ]]; then source=occlusion; options=(-DCLEAN_BACKGROUND); fi
    if [[ $pass == refine ]]; then source=occlusion; options=(-DCLEAN_BACKGROUND -DPATCH_MATCH); fi
    args=(-V "${options[@]}" "${flags[@]}" --target-env vulkan1.1 --source-entrypoint main -e CS "$(dirname "$0")/$source.comp")
    "${GLSLANG_VALIDATOR:-glslangValidator}" "${args[@]}" -o "$1/lab_$pass.spv"
    spirv-val --target-env vulkan1.1 "$1/lab_$pass.spv"
    "${GLSLANG_VALIDATOR:-glslangValidator}" "${args[@]}" --vn "lab_$pass" -o "$1/lab_$pass.h"
done
