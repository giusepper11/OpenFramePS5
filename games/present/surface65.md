# Lab 65 — compact AGC UHD PQ

See [Labs 66 and 67](surface66-67.md) for the independent AGC archive and borrowed surface tests.

Use the [Lab 64 environment](surface64.md), including the pinned private kit,
its prepared GLSL and NGS files and the Hangar packaging slot. Keep all
generated shader sources, packs, images, captures and logs local.

The compact mode keeps two linear RGBA16F endpoints. The synthetic renderer
rounds its output to PQ10 and decodes it directly into each endpoint. Real
presentation re-encodes the endpoint. This removes both packed history
copies. The final reconstruction rounds RGB to binary16, encodes PQ10 and
writes the packed word through four normalized byte lanes. There is no
intermediate 8-bit RGB conversion. The pack builder checks the input graph,
reconstruction source and resulting private pack digest.

Slot 0 always holds real frames. Only after its flip is confirmed can the
graph use slot 1 as a write-only scratch image and then overwrite it with
the midpoint. These roles belong to disjoint lists. Both use the same
64 KiB tiled layout. Do not extend this rule to asynchronous presentation
without tracking slot retirement. The measured memory excludes driver and
process overhead. An external renderer retaining additional source surfaces
would change the budget.

## Reproduction

Start with other lab switches unset. Use new output directories for each
build. The capture and stress options are mutually exclusive.

```bash
package() {
    bash games/present/package_viewer.sh hangar "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$OUT/$1"
}
OF_SURFACE63=1 OF_CAPTURE65=1 package vk
OF_NATIVE_LAB=64 OF_CAPTURE65=1 package baseline
OF_NATIVE_LAB=64 OF_COMPACT65=1 OF_CAPTURE65=1 package compact
OF_NATIVE_LAB=64 OF_STRESS65=1 package stress64
OF_NATIVE_LAB=64 OF_COMPACT65=1 OF_STRESS65=1 package stress65
```

Use the Lab 64 host recorder check with the additional compiler flag
`-DLAB_COMPACT65` and `$OUT/compact/link/flow65.ngp`. Recording does not
submit GPU commands. On hardware, verify build numbers, HDR status,
release and matching process exit separately. Capture mode writes the final
two tiled surfaces after timing to a new file in /data/openframe. Allow
63.75 MiB per run and retrieve the file reported by the diagnostic.

```bash
cc -std=c99 -Wall -Wextra -Werror -O2 games/present/compare65.c -o "$OUT/compare"
"$OUT/compare" vk.bin baseline.bin reference.ppm
"$OUT/compare" baseline.bin compact.bin compact.ppm
python3 -B games/present/compare_hdr64.py vk.log baseline.log compact.log > captures.csv
python3 -B games/present/compare_hdr64.py stress64.log stress65.log > stress.csv
```

Each optional preview shows the two midpoint PQ code images above a
32× absolute error view. Preview sampling uses every fourth pixel on each
axis. Measurements cover every visible pixel and reject invalid alpha or
file lengths. These are code differences, not perceptual HDR scores.

## Physical PS5 observations

One capture per backend, in table order. Each completed 120 synthetic
pairs, 239 intervals, 120 distinct midpoints, one late interval and zero
timestamp fallbacks at 59.69 flips/s.

| Build | Graph MiB | Extra history MiB | Auxiliary | Video MiB | Peak MiB | MID p95 ms |
|---|---:|---:|---:|---:|---:|---:|
| Vulkan 63 | 276.73 | 63.28 | 32 bytes | 64 | 404.01 | 8.269 |
| AGC 64 | 228 | 64 | 2 MiB | 64 | 358 | 8.261 |
| Compact AGC 65 | 164 | 0 | 2 MiB | 64 | 230 | 7.515 |

Compact graph memory includes 128 MiB of endpoint history, 34 MiB of
working images and 2 MiB of fixed resources. Sharing the retired output
saves 64 MiB. Eliminating separate packed history saves another 64 MiB.

Final pair comparison over 8,294,400 pixels per frame. A pixel is counted
once if any RGB channel differs. MAE is per channel on the 0–1023 scale.

| Comparison | Frame | Changed | Above one code | MAE | Max |
|---|---|---:|---:|---:|---:|
| Vulkan to AGC | Real | 9947 | 0 | 0.00039975 | 1 |
| Vulkan to AGC | Mid | 624174 | 101615 | 0.08242549 | 116 |
| AGC to compact | Real | 0 | 0 | 0 | 0 |
| AGC to compact | Mid | 4146 | 7 | 0.00021593 | 2 |
| Vulkan to compact | Mid | 624312 | 101647 | 0.08244755 | 116 |

The previous sampled signatures alone missed the small changes between
AGC variants. The larger Vulkan differences remain unexplained.

### Serialized producer load

Compact ran first, then baseline. Each phase begins with a fresh seed and
repeats rendering the same incoming endpoint one, four or eight times.
Each pass waits for completion. Work per pair sums CPU elapsed source,
real and midpoint operations excluding flips. It includes fence waits.

| Source passes | AGC work ms | Compact work ms | AGC MID p95 ms | Compact MID p95 ms |
|---:|---:|---:|---:|---:|
| 1 | 9.164 | 8.662 | 8.263 | 7.516 |
| 4 | 9.971 | 9.748 | 8.249 | 7.492 |
| 8 | 11.115 | 11.193 | 8.136 | 7.483 |

All phases sustained 59.69 flips/s with one late interval each. Repeating
the producer also repeats compact input conversion. The slight increase
at eight passes needs more trials. No simultaneous game workload, panel
measurements or HDMI metadata validation were performed. Both stress runs
confirmed blank, release and process exit. AppMgr also logged 0x80aa001a
for the shell exit path after NOTE_EXIT, as in Lab 64. The original title
was restored and verified by SHA-256.
