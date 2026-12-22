# Lab 64 — native AGC UHD HDR

See [Lab 65](surface65.md) for compact output, full-frame comparisons and synthetic load tests.

This private standalone build uses the [Lab 63](surface63.md) source,
PQ transfer functions, display loop and GPU summary. It loads only the
verified Flow 33 FP16 pack. It uses scheduled AGC V3 commands, linear
FP16 endpoints, two command spans and one shared write-only scratch and
midpoint allocation. The linker checks for native AGC and VideoOut imports
and rejects Vulkan and Mesa symbols. The Hangar slot is PPSA99321.

## Reproduction

Use the Lab 63 environment and the [pinned FGNG checkout](native_graph/README.md)
at 818e3108fc49ed38324f4fdb3623a7db08ff30a0. Leave other experiment
switches unset. Keep generated shaders, binaries and captures private.

```bash
game=games/present/native_graph
cc -std=c99 -Wall -Wextra -Werror -O2 -DLAB_HDR64 -DLAB_AGC_V3 -DLAB_AGC_BARRIERS \
    -I"$FGNG_SOURCE/gpu" "$game"/{check,recorder}.c \
    "$FGNG_SOURCE"/gpu/{ng_graph,ng_gpu_words}.c -o "$OUT/check64"
"$OUT/check64" "$OF_HDR_PACKS/33/lsfg4-fp16.ngp"
OF_NATIVE_LAB=64 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/agc64"
python3 -B games/present/compare_hdr64.py agc*.log vk*.log > results.csv
```

The host checks command recording only. On console, check each build marker,
confirmed blank, release and matching process exit. Use the same HDR sink
and 60 Hz presentation settings for both builds. The CSV requires complete
status and signature samples. A signature covers 192 pixels.

## PS5 observations

Three AGC runs followed by five Vulkan runs. Two Vulkan captures missed
the last pair of signatures and were excluded. Each retained run used 120
synthetic pairs, 239 intervals and no timestamp fallback. All six observed
59.69 flips/s, one interval above 25.025 ms and 120 midpoints distinguishable
from both endpoints at the sampled pixels. Output status remained 2 for
both resolution and dynamic range. All processes exited and the original
image was restored with a matching digest.

| Backend | Graph MiB | History MiB | Auxiliary | Video MiB | Tracked peak MiB |
|---|---:|---:|---:|---:|---:|
| AGC | 228 | 64 | 2 MiB | 64 | 358 |
| Vulkan | 276.73 | 63.28 | 32 bytes | 64 | 404.01 |

AGC counts rounded direct allocations including graph code and command
storage. Vulkan counts tracked resources and imported display slots.
Neither includes complete process or driver memory. The peak difference
was 46.01 MiB (11.39%). Allocation reuse and accounting differ by backend.

| Run | MID mean ms | MID p95 ms | MID max ms |
|---|---:|---:|---:|
| AGC 1 | 8.207 | 8.259 | 16.813 |
| AGC 2 | 8.221 | 8.261 | 16.778 |
| AGC 3 | 8.199 | 8.250 | 16.814 |
| Vulkan 3 | 8.252 | 8.267 | 18.482 |
| Vulkan 4 | 8.283 | 8.260 | 18.424 |
| Vulkan 5 | 8.268 | 8.269 | 18.303 |

Timing includes the initial seed, conversion, generation, sampled checks
and completion wait. It excludes scene rendering and flip confirmation.
Median per-run p95 differed by 8 µs. These short fixed-order tests cannot
establish a general speed advantage.

The first and last real signatures matched across backends (114c381f,
e9ff7c4b). Midpoint signatures were repeatable within each backend but
differed across them (AGC 4e353690, 7b44c9a7 and Vulkan 6a8a2807, cecb5952).
The sampled PQ reference bands passed. Full-frame visual equivalence,
HDMI metadata, panel luminance and performance alongside a game remain
unverified.
