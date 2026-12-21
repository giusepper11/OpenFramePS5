# Surface Lab 17 — Portable Flow 33 policy on Sponza

[Lab 16](surface16.md) combined adaptive X2 timing and Direct recovery
in Hangar RT. This run uses the same [C99 policy](profile.h) with
Sponza, a rasterized scene. Both applications supply final color through
the lab presenter with two Vulkan devices in one process, three 1080p
SDR slots and a private LSFG 4.0 Flow 33 graph at 3840×2160 internally.

## Integration

Zero the profile, recovery and pacer per stream. Attach the two state
pointers, set automatic to one and confirm a seed before input 1.
Call lab_profile_source once per consecutive input with the producer
duration in microseconds. In X2, call lab_profile_mid after confirming
MID to schedule the next producer start if another input follows.
The offset uses measured work and confirmed flip intervals. In Direct,
skip MID and start the next input after confirmed REAL.

Two consecutive durations of at least 24 ms trigger Direct. Twelve
consecutive durations at or below 18 ms restore X2 with fresh timing
history. The presenter owns the buffers, graph history and flip events.
This isolates scheduling from renderer code. It still requires an
application adapter and does not provide system-wide capture.

## Protocol

After 120 warm-up pairs, each workload runs first with fixed X2
(7.5 ms offset) and then with the integrated policy. The isolated
case delays every fourth input. Sustained load delays inputs 61–180
in each 300-input cycle. These **synthetic** delays hold publication
until 26 ms after producer start. They add no rendering passes.
They test delivery timing and cannot predict GPU contention in Hangar.
Phase 7 runs normally for 900 inputs.

## PS5 results

[Phase data](ps5-v17-sponza.csv) uses microseconds. The table shows
p95 in milliseconds from producer start to VideoOut confirmation of
the source (REAL) or its first output (MID in X2, REAL in Direct).
Late REAL counts consecutive source flip intervals above 41.708 ms.
These timings exclude controller and display panel latency.

| Phase | Load | Policy | Sources/s | Flips/s | Direct | MID | REAL p95 | First p95 | Late REAL |
|---:|---|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | Normal | Fixed | 29.920 | 59.840 | 0 | 300 | 42.513 | 25.828 | 1/300 |
| 2 | Normal | Integrated | 29.970 | 59.940 | 0 | 300 | 34.944 | 18.257 | 0/300 |
| 3 | Isolated | Fixed | 26.601 | 53.201 | 0 | 300 | 59.130 | 42.448 | 76/300 |
| 4 | Isolated | Integrated | 26.640 | 53.280 | 0 | 300 | 59.652 | 42.971 | 75/300 |
| 5 | Sustained | Fixed | 24.975 | 49.950 | 0 | 600 | 59.151 | 42.469 | 240/600 |
| 6 | Sustained | Integrated | 29.920 | 46.875 | 260 | 340 | 38.442 | 33.168 | 2/600 |
| 7 | Normal | Integrated | 29.970 | 59.940 | 0 | 900 | 34.037 | 17.352 | 0/900 |

Under sustained delays the policy entered Direct twice and resumed
X2 twice. Late source intervals fell from 240 to 2 at the cost of
260 skipped midpoints and fewer total flips per second. Isolated
delays did not trigger Direct and first-output p95 rose by 0.523 ms.

The final 30.030 seconds produced 900 REAL and 900 MID flips with
no late intervals or fallback. Tracked renderer and graph allocations
remained at 481,821,512 and 156,481,856 bytes respectively. The run
confirmed blanking and process exit. This single run validates the
shared policy on a second application. It does not assess visual
quality or long-term stability.

## Reproduction

Use the [private graph prerequisites](surface14.md#reproduction) and
[Sponza assets](viewers.md#reproduction) with a fresh output directory.
Keep binaries, private headers, packs and raw logs outside the repository.

```sh
bash games/present/check.sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --bench17
python3 -B games/present/test_analyze_lab9.py
OF_SURFACE17=1 OF_LAB17_HANGAR_SLOT=1 bash games/present/package_viewer.sh sponza \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
python3 -B games/present/analyze_lab9.py --lab17 < viewer.log > lab17.csv
```

The slot override temporarily uses the Hangar title identity for
Sponza. Omit it for the usual Sponza identity. On an idle test console
verify a backup before replacing the image, read back the test image
and capture the automatic run. After exit, restore the backup and
verify the restored image against the original SHA-256.
