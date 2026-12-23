# OpenFrame 0.4.0 preview — completed color source handoff

**Decision — pass for this renderer and fixed profile.** Two existing GPU
inputs sustained 29.97 real and 59.94 displayed FPS with 24 MiB of tracked
incremental storage. Keep the producer contract explicit in any subsequent
integration. If a renderer cannot demonstrate compatible physical storage,
completion and retirement, use ordinary presentation. Budget a separate
experiment for conversion, staging or variable registration.

## Hardware evidence

[Timing distributions](lab79/metrics.csv) · [Sampled frame traces](lab79/traces.csv) · [Memory and lease ledger](lab79/ledger.csv)

| Phase | Evidence | Verdict |
|---|---|---|
| 79.0 Real-only | 9,000 real intervals in 300.300009 s, no missed deadlines | Pass |
| 79.1 Acquisition | 61 acquisitions and releases, two peak leases, no midpoint or SDK allocation | Pass |
| 79.2 Offscreen | 60 generated pairs, 59 changes between consecutive sampled outputs, both color patches verified | Pass for sampled content |
| 79.3 Short X2 | 120 confirmed display intervals in 2.001988 s, 60 pairs, 2.721 ms p95 generation | Pass |
| 79.3 Sustained X2 | 9,000 pairs, 18,000 intervals in 300.300011 s, 9,001 leases acquired and released | Pass |
| 79.4 Recovery | Four resets in each of two runs, 60/60 and 10/10 leases returned | Pass for injected events |

Recovery injects delayed readiness, an ID gap, a cut and a held pair
representing an unavailable midpoint. Each event leaves the real path
active. The second run uses a new display registration and view. Both runs
use real-only flips. They exercise state recovery without intentionally
stalling a hardware fence or showing a stale midpoint. The busy case is
a software simulation of backpressure.

### Sustained results

Values are p50 / p95 / maximum in milliseconds. The first real flip
precedes the measured intervals. Each steady run displayed 9,001 real
frames including that first flip. X2 added 9,000 midpoints.

| Metric | Baseline | X2 |
|---|---|---|
| Producer starts | 33.393 / 33.452 / 33.862 | 33.377 / 33.786 / 33.877 |
| Confirmed display intervals | 33.367 / 33.372 / 33.475 | 16.683 / 16.689 / 16.814 |
| Producer fence wait | 0.003 / 0.003 / 0.020 | 0.804 / 1.107 / 1.346 |
| Input lease | — | 36.140 / 36.609 / 37.178 |
| GPU generation | — | 2.708 / 2.718 / 2.738 |
| Launch to real flip | 66.214 / 66.468 / 66.538 | 49.600 / 49.866 / 49.941 |
| Scanout conversion per real interval | 0.145 / 0.150 / 0.230 | 0.287 / 0.293 / 0.375 |

Producer launch rates were 29.9742 and 29.9725 Hz. The measured display
rates were 29.9700 and 59.9401 Hz. Mean generation was 2.708 ms. X2
increased median residual fence wait by 0.801 ms without missing a display
deadline. No reuse was attempted while held. Neither long window recorded
a bypass, reset, timestamp fallback or missing telemetry record. The
application reported completion and its process exit was confirmed.

Median launch-to-real-flip was 16.614 ms shorter in X2. The baseline
launches the next render before a half-rate flip, whereas X2 launches it
after the intervening midpoint and before a full-rate real flip. This
scheduling difference prevents attributing the delta to interpolation
alone. A midpoint still requires the newer real image to be ready.

### Incremental GPU memory

| Tracked storage | Baseline | X2 |
|---|---:|---:|
| Renderer-reported peak | 517,059,032 B | 517,059,032 B |
| Two producer inputs | 20 MiB | 20 MiB |
| Two BGRA display targets | 20 MiB | 20 MiB |
| Conversion commands | 2 MiB | 2 MiB |
| SDK fixed, work and commands | 0 | 14 MiB |
| Dedicated midpoint | 0 | 10 MiB |
| **Tracked increase** | **0** | **24 MiB** |

The SDK made three requests and returned all three allocations, with zero
outstanding bytes. One midpoint request rounded to 10 MiB and was released
after shutdown. Both were live together at peak. The input pair remained
fixed and no staging input was allocated. Shared renderer counters are
reported separately to avoid double-counting imported images. Platform
internals, uninstrumented driver allocations and total system peak remain
unknown. The 24 MiB figure covers the measured incremental GPU allocations,
not an application-wide guarantee.

## Scope

This experiment uses the cooperating Hangar RT homebrew renderer, a scripted
camera, two existing final-color inputs and one generated midpoint. It runs
without ViceTuner and without its memory reservation. The renderer knows
the images and their exact lifetimes. No application discovery, interception,
engine switching, generic game compatibility, HDR or 4K result follows.

### Integration contract

Use the [portable source](frame-source.md) independently or the
[optional AGC adapter](../sdk/README.md#borrow-completed-frames). Supply a
fresh view for each output lifetime, two disjoint GPU-visible inputs and a
dedicated midpoint. Match the fixed 1920 × 1080 opaque SDR profile, full
range sRGB, BT.709, RGBA8 UNORM, single level/sample, uncompressed 64 KiB
R_X tiles, no extra swizzle, zero SDK pitch, 64 KiB alignment and at least
8,847,360 bytes per surface. Distinct addresses alone cannot prove physical
disjointness. Confirm the producer fence, visibility and exact frame identity.

| Offer | Retained after the call sequence | Native submissions |
|---|---|---|
| A100 | A100 in the portable source | None |
| B101 | B101 after successful generation | A100, B101 |
| A102 | A102 after successful generation | A102 |
| B103 | B103 after successful generation | B103 |

The renderer waits for the previous midpoint consumer to retire before
generation. It may reuse an input only after the lease and all other reads
end. Lab 79 uses the existing GPU RGBA-to-BGRA conversion into two scanout
buffers. Both modes pay for these buffers. Zero-copy here refers exclusively
to AGC reading the original inputs. The display pass still writes pixels.

On a cut or deadline expiry, discard an unsubmitted pair through the
adapter reset. Reject incompatible metadata before borrowing. Restart on
BYPASS, close on FAILED or INVALID, quarantine every referenced mapping
on IN_FLIGHT. Test uncertain completion on the host only.

## Reproduction

Hardware setup used a PS5 (Slim reported by the lab owner, firmware 13.60
confirmed by the console), 1080p SDR VideoOut B8G8R8A8, Flow 33 X2, AGC ABI 1.
The application requested SDR. Physical HDMI mode and panel HDR state were
not independently captured. The test measures confirmed VideoOut flips.

| Component | Revision or SHA-256 |
|---|---|
| OpenFrame implementation | `2699b6b1692b3530bdf05b787afae2e77ddac905` |
| Portable source origin | `4fd2f9b35ac08e79ea7cc2a21a61c6806c17ea27` |
| PS5_Vulkan | `7f492b4c6f67a4e8c8c67a4272cfeef22abea9cc` |
| RADV | `1ba9874f478657ccf6da72ce55f0260164cc0bd0` |
| Platform SDK | `b83202be73e930050e00de0f1b4d9ec46c0391bf` |
| FGNG | `818e3108fc49ed38324f4fdb3623a7db08ff30a0` |
| Tested ELF | `9ad6f519eceb11c9d1c6a60d809d67adf8452d07c8005f80f45c5436f05ae014` |

Use the full checkout for the lab and repository checks. Install project
dependencies with pnpm and prepare the pinned native tools, local shader
kit and Hangar OPS1 v2 scene with credits per the SDK and Lab 76 guides.
Use a fresh output directory. Keep images, assets and raw logs local.

```sh
pnpm exec openspec validate --all --strict --no-interactive
node --test tests/ps5/test_analyze_embedded.mjs
cmake -P cmake/check.cmake
cc -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -no-pie -Iinclude tests/test_frame_source.c src/frame_source.c src/plan.c -o sourcecheck
./sourcecheck
cc -std=c99 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer \
  -no-pie -Iinclude -Isdk/include -Igames/present/native_graph -DLAB_SDK72 -DOF_TEST_BRIDGE \
  sdk/agc.c sdk/agc_source.c sdk/test_agc.c sdk/test_bridge.c sdk/example.c \
  src/frame_source.c -o bridgecheck
./bridgecheck bridge
bash sdk/build.sh "$PS5_VULKAN" "$OUT/sdk"
OF_NATIVE_LAB=76 OF_SOURCE79=1 bash games/present/package_viewer.sh hangar \
  "$PS5_VULKAN" "$HANGAR" "$HG_CREDITS" "$OUT/lab79"
python3 -B games/present/analyze79.py "$LOG" "$OUT/measurements"
```

The host run used native Linux tools under WSL. All 35 strict OpenSpec
checks, 3 Node tests, 36 CTest cases and 3 relocated consumer tests passed.
Both synthetic sanitizer runs passed. The mock injected a second-submit
failure and uncertain completion. It verified four submissions for three
pairs and retained the final two leases on simulated IN_FLIGHT. The
installed sample compiled and linked relocatably against both native
archives. The lab linked the complete application with the platform runtime.

## Hardware method

Views 1–5 each use 60 intervals. View 6 repeats recovery after reopening
VideoOut. Views 7 and 8 each start with one real frame followed by 9,000
intervals between successive real frames. The renderer queues the next
render before confirming the current real flip. Baseline uses half-rate
flips. X2 interleaves a generated flip at full rate. Each window starts
with fresh history. Samples include the first interval but exclude the
initial load and first real flip. The trace retains the first three
intervals, each 900th interval and the last interval.

The GPU producer writes alternating final-color targets. A Vulkan fence
precedes the HUD and deterministic marker writes. The lab publishes a
synthetic monotonically increasing timestamp equal to producer index plus
one for lease checks. Timing measurements use process and VideoOut clocks
in microseconds. Readback samples two colored patches and 133 tile locations
during offscreen validation. No extra GPU readback target is allocated.
The scanout check samples swapped channels in memory. These checks detect
channel reversal and stale samples, but do not quantify interpolation
quality, prove every pixel or measure photons at the panel.

A missed deadline means an interval over 50 ms in real-only mode or 25 ms
in X2. Wait measures residual producer fence wait. Lease measures acquisition
to release. Generation measures GPU work excluding the seed, preparation,
scanout conversion and presentation. Conversion measures elapsed time around
the synchronous GPU swap passes. Start-to-flip covers render launch to the
corresponding real flip, including scheduling. It is not input-to-photon
latency. Recovery windows include skipped frames and resets, so their
lease and generation summaries are diagnostic only.
