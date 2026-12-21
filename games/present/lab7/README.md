# Surface Lab 7 — Orbit and LSFG 4.0

## 7B — Two logical devices in one process

The title creates two Vulkan instances and checks that the live logical
device handles differ. A worker renders synthetic Orbit frames on the
first device dedicated to scene generation. The viewer runs the private
LSFG 4.0 flow-50 graph and owns VideoOut on the other device. Both import
two 10 MiB regions of the same host allocation as coherent storage buffers.
On PS5 the allocation uses direct memory. The test requires successful
import on both devices. There is no socket, external producer or full-frame
CPU copy. The CPU waits for the producer fence and checks three sequence
markers before publishing the input. The viewer finishes its MID read
before the worker may reuse the older slot. This measures a gated handoff
on one physical GPU. It does not demonstrate parallel GPU workloads or
cross-process sharing.

Use the [private kit](../lsfg4.md#private-reproduction) and the same
Hangar setup as 7A. Run from the repository root with a fresh output path.

```sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --dual7
OF_SURFACE7=2 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
```

On lavapipe the host check compared all visible tiled pixels for 121 REAL
and 120 MID frames with their linear references. The sequence of 241 grid
signatures matched the 7A long run. The console package reuses the Hangar
title ID. Back up the installed image before replacement, verify the
uploaded image, run the viewer alone and restore the original after exit.
Keep the generated package private.

### PS5 Slim 13.60 — 2026-12-21

A single automatic run confirmed build 7B, route 7, distinct devices and
successful input import. Output was 1080p SDR with internal 4K processing.
After the initial REAL flip, the worker received a request for each new
input, scheduled 7.5 ms after the preceding MID for subsequent pairs.

| Metric | Result |
|---|---:|
| Timed REAL / MID / HOLD | 1,800 / 1,800 / 0 |
| Confirmed flips per second over 60.076685 s | 59.923 |
| Intervals over 25.025 ms | 1 |
| Flip interval p95 / p99 (ms) | 16.689 / 16.695 |
| Producer work p95 (ms) | 0.128 |
| MID work including probe and fence p95 (ms) | 8.253 |
| Request to REAL flip p95 (ms) | 42.523 |
| Blocked slots / late producer frames / timestamp fallbacks | 0 / 0 / 0 |

All 1,800 REAL transitions changed grid signature. Each of 1,800 MIDs
differed from both endpoints and their mean on the 48-point grid. Final
REAL and MID signatures were `5e17c4a4` and `f36e2289`. Three display
slots recorded 1,201 / 1,200 / 1,200 flips including the seed, with
3,600 retirements and a confirmed blank. The viewer completed and exited.
The restored Hangar image matched the backup by SHA-256. These are
application timings. Panel appearance, controller latency and performance
with a commercial game remain unmeasured.

## 7A — Two processes

A standalone Vulkan producer dispatches the synthetic Orbit shader into
two linear 1920×1080 BGRA8 regions. Each process imports those pages on
its own device. The producer waits for its fence, checks a frame marker
and publishes the sequence and signature. The consumer checks all three
markers, the sequence and the 48-point signature before using the frame.
The next request releases the slot from two frames ago after its last
MID read. The final receipt follows viewer GPU cleanup. Requests are
gated, so the test does not establish concurrent GPU execution.

Use only synthetic inputs and trusted local processes. The protocol uses
loopback UDP port 39177 without authentication and world-readable pages.
Route 5 uses named shared memory. Route 6 uses a shared file.

### Linux host

With the [private kit](../lsfg4.md#private-reproduction), a single Vulkan
ICD supporting host import and the Hangar scene used by the viewer, run
these checks sequentially from the repository root.

```sh
bash games/present/lab6/check_import.sh "$SCENE_BIN" --gpu7
bash games/present/lab6/check_import.sh "$SCENE_BIN" --gpu7-long
```

On lavapipe the short run produced identical visible bytes for three REAL
and two MID frames across both transports with copied and imported viewer
input. The long run used route 5 and imported input for 121 REAL and 120
MID frames. Each visible tiled pixel was checked against the shared source
or linear graph output. This checks transport, reuse and presentation.
It does not establish hardware throughput or interpolation quality.

### PS5 Slim 13.60 — 2026-12-21

Build the isolated producer check and producer with the same pinned
PS5_Vulkan checkout as the viewer, LLVM tools and shader prerequisites.

```sh
bash games/present/lab7/build.sh "$PS5_VULKAN" "$NEW_OUTPUT_DIR"
```

Run `preflight.elf` separately before considering the paired test.
It creates an exclusive report at `/data/openframe/surface7-preflight.txt`.
Require three successful frame checks and `complete=1`. Preserve the report
before repeating. The paired build uses `shared5.elf` and the Hangar
viewer packaging command with `OF_SURFACE7=1` and the private kit.
Keep all generated assets private.

The standalone producer process reported zero bytes from
`sceKernelGetDirectMemorySize`. Vulkan reported zero heaps and zero memory
types. Orbit pipeline creation succeeded, but allocation of the 4-byte
frame counter returned `VK_ERROR_FEATURE_NOT_PRESENT` and host import
also failed. The process exited with status 1 before submitting a frame.
The paired 7A viewer was not launched. This result applies to the tested
auxiliary process and driver. The 6B viewer runs in a title context.
