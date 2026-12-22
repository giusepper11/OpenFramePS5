# Shared by the PS5 linker and the host import check.
agc_flags=()
for option in OF_AGC14 OF_AGC_V2 OF_AGC_V3 OF_AGC_TILED OF_AGC_BARRIERS; do
    [[ ${!option:-0} == 0 || ${!option:-0} == 1 ]] || { echo "Expected 0 or 1 for $option" >&2; exit 2; }
done
if [[ ${OF_AGC_V3:-0} == 1 ]]; then
    [[ ${OF_AGC14:-0} == 1 ]] || { echo "V3 requires OF_AGC14=1" >&2; exit 2; }
    agc_flags+=(-DLAB_AGC_V3)
    if [[ ${OF_AGC_TILED:-0} == 1 ]]; then agc_flags+=(-DLAB_AGC_TILED); fi
    if [[ ${OF_AGC_BARRIERS:-0} == 1 ]]; then agc_flags+=(-DLAB_AGC_BARRIERS); fi
elif [[ ${OF_AGC_TILED:-0} == 1 || ${OF_AGC_BARRIERS:-0} == 1 ]]; then
    echo "Layout and barrier variants require OF_AGC_V3=1" >&2
    exit 2
fi
if [[ ${OF_AGC_V2:-0} == 1 || ${OF_AGC_V3:-0} == 1 ]]; then
    [[ ${OF_AGC14:-0} == 1 ]] || exit 2
    agc_flags+=(-DLAB_AGC_V2)
fi
