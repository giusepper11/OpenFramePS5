# Hangar RT diagnostics 48–50

Use the [viewer prerequisites](viewers.md#reproduction), a private verified
SDR kit in `OF_NGP_KIT` and the pinned GPU sources in `FGNG_SOURCE`.
Start with other lab options unset. Build one image at a time with a fresh
output directory for each invocation. The renderer stays on Vulkan. AGC
executes the generation graph with linear surfaces and scheduled barriers.
Keep the generated artifacts private.

```sh
build_hangar() {
    bash games/present/package_viewer.sh hangar "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$1"
}
OF_SURFACE15=1 build_hangar "$OUT/vulkan48"
export OF_AGC14=1 OF_AGC_V3=1 OF_AGC_BARRIERS=1
OF_SURFACE15=1 build_hangar "$OUT/agc48"
OF_SURFACE14=1 OF_LOAD49=1 build_hangar "$OUT/stress49"
OF_SURFACE14=1 OF_GRAPH50=1 build_hangar "$OUT/time50"
OF_SURFACE15=1 OF_GRAPH50=1 build_hangar "$OUT/quality50"
OF_SURFACE14=1 OF_GRAPH50=1 OF_LOAD49=1 build_hangar "$OUT/stress50"
```

Run these host checks with the same kit and source checkout. They validate
manifest reconstruction and simulated command recording without GPU submission.

```bash
g=games/present/native_graph
python3 -B "$g/test_resize50.py"
cc -std=c99 -O2 -Wall -Wextra -Werror -DLAB_AGC_V3 -DLAB_AGC_BARRIERS -I"$FGNG_SOURCE/gpu" "$g"/{test_resize_graph,recorder}.c "$FGNG_SOURCE/gpu"/{ng_graph,ng_gpu_words}.c -o "$OUT/check50"
"$OUT/check50" "$OUT/time50/link/graph1080.ngp" 1920 1080
"$OUT/check50" "$OUT/time50/link/graph1440.ngp" 2560 1440
```

Use an idle test console, save and verify the original image, verify each
installation by readback and collect logs from before launch through process
exit. Check for GPU faults, confirm the blank handoff and match the exiting
PID to the launched process. Restore and verify the original image.

```sh
python3 -B games/present/compare_lab48.py vulkan48.log agc48.log > quality.csv
python3 -B games/present/analyze_lab49.py stress49.log > stress.csv
python3 -B games/present/analyze_lab50.py time50.log quality50.log agc48.log > graph.csv
python3 -B games/present/analyze_lab49.py stress50.log > stress50.csv
```

* Lab 48 uses the Lab 15 protocol to compare two camera steps for each
  flow. Each phase samples 8,040 locations on 120 generated frames against
  rendered midpoint references. Additional reference renders affect timing.
* Lab 49 targets 20, 24, 27, 30 and 32 ms with an adaptive Vulkan compute
  dispatch into separate scratch storage. Use achieved producer wall times,
  which include CPU work and waits. DIRECT is capped at half refresh.
  Compare real frame intervals above 41.708 ms over 120 pairs, including
  startup. X2 has no extra producer delay. The round count is the last
  frame's only. The controller changes the synthetic workload across runs.
* Lab 50 keeps source and display at 1920×1080 SDR. It varies the internal
  Flow 33 graph, including input and output conversions. The two smaller
  graphs use experimental layouts derived from the pinned 4K template
  with the same pyramid depth. 1080p maps directly, 1440p uses bilinear
  resampling and 2160p uses the original 2×2 output average. The timing run
  warms up for 60 pairs then measures 240 pairs per size. The quality run
  repeats the Lab 48 camera paths. Graph allocations exclude the renderer
  and may differ from peak process memory.
  The combined load run repeats DIRECT and then tests Flow 33 at 1440p
  and 1080p for each of the five Lab 49 targets.

## PS5 measurements

The two Lab 48 runs matched in source, rendered reference and masks across
5,788,800 sample locations per backend. Every generated signature differed.
The largest difference in reported mean absolute error (MAE) against the
reference was 0.0011 on the 8-bit scale. This measures reference accuracy
on this camera path and does not establish pixel equivalence.

| 4K flow | Vulkan MAE, step 2 / 8 | AGC V3 MAE, step 2 / 8 |
|---|---|---|
| 50 | 2.9113 / 3.5664 | 2.9104 / 3.5660 |
| 33 | 3.2229 / 3.7956 | 3.2218 / 3.7946 |
| 25 | 3.5382 / 4.0737 | 3.5373 / 4.0726 |

Lab 50 reproduced both 4K Flow 33 quality signatures and raw totals.
GPU time covers native execution. MID time includes the conversion path.
Large errors have summed absolute RGB error of at least 96. All three
timing phases averaged 59.82 displayed frames/s at normal load.

| Graph | Allocated MiB | GPU p95 ms | MID p95 ms | MAE, step 2 / 8 | Large errors, step 8 |
|---|---:|---:|---:|---|---:|
| 2160p | 134 | 6.905 | 7.458 | 3.2218 / 3.7946 | 2.47% |
| 1440p | 74 | 5.269 | 5.678 | 3.7433 / 4.4494 | 3.06% |
| 1080p | 48 | 4.700 | 5.045 | 3.4848 / 4.5169 | 3.48% |

At step 2 the direct 1080p path has lower MAE than 1440p, while PSNR
falls from 27.90 to 27.08 dB. At step 8 the echo proxy rises from 1.09%
at 4K to 1.47% at 1440p and 1.86% at 1080p.

### Additional Vulkan load

Two calibration runs saturated the iteration limit. The final sweeps used
6,144 workgroups with 64 lanes and up to 24,576 iterations. Across the two
sweeps, observed producer medians stayed within 0.4 ms of the targets.
Each X2 entry shows real / displayed FPS. DIRECT was repeated in each sweep.

| Target ms | DIRECT FPS | 4K Flow 33 | 4K Flow 25 | 1440p Flow 33 | 1080p Flow 33 |
|---|---|---|---|---|---|
| 20 | 29.97 | 29.72 / 59.45 | 29.72 / 59.45 | 29.85 / 59.69 | 29.85 / 59.69 |
| 24 | 29.97 | 29.72 / 59.45 | 29.72 / 59.45 | 29.72 / 59.45 | 29.72 / 59.45 |
| 27 | 29.97 | 20.09 / 40.18 | 20.97 / 41.94 | 23.74 / 47.48 | 29.72 / 59.45 |
| 30 | 29.97 | 19.93 / 39.85 | 19.93 / 39.85 | 19.93 / 39.85 | 19.98 / 39.96 |
| 32 | 27.14–27.45 | 19.93 / 39.85 | 19.93 / 39.85 | 19.93 / 39.85 | 19.93 / 39.85 |

At 27 ms, late real intervals per 120 pairs were 117, 102, 62 and 1
respectively across the four X2 columns. The 1080p path maintained
cadence with a latency cost. Its p95 from render start to presentation
of the real frame was 49.94 ms versus 33.19 ms for DIRECT. This excludes
controller input and display response. At 30 ms even 1080p had 119 late
real intervals. These are single short runs with synthetic extra work.
Use the results as operating points for further testing across games.
