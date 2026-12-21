# Surface Lab 5

Two cooperating PS5 processes exchange synthetic 1080p BGRA8 frames.
The producer creates a named POSIX shared memory object (route 5)
and a regular file fallback (route 6), exclusively with mode 0644.
Only the producer writes them. Use only synthetic content on a trusted
console. Other local users may read these pages and the local control
channel is unauthenticated. The viewer opens the first available object
read-only, checks its size and header and copies each frame into mapped
Vulkan history. LSFG and VideoOut remain in the viewer.

A 16 KiB control page precedes two 10 MiB slots. A release store publishes
each completed frame and the consumer checks the sequence with acquire
loads and validates a 48-point signature. Each request releases the
input two frames back after its final GPU read. Only 12-byte requests
travel over UDP on 127.0.0.1 port 39175. No TCP or socket pixel transfer
is used. A missing or invalid request ends the run on timeout or error.
After the final flip, display shutdown and GPU cleanup, the viewer sends
a completion request and waits for the shared receipt. Only the creator
unlinks objects it created.

## Reproduction

Run `bash games/present/check_shared5.sh` from the project root on Linux.
It checks every pixel on both routes, the gated worker, invalid sequence
rejection, the final signature and release. The transport test uses a CPU
target. For hardware use the [Lab 4 prerequisites](surface4.md#reproduction).

```sh
"$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c99 -O2 -Wall -Wextra -Werror \
  -DBR_PRODUCER games/present/shared5.c -o Surface5BProducer.elf
OF_SURFACE5=1 bash games/present/package_viewer.sh hangar \
  "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
```

Leave OF_SURFACE4 unset. Back up the Hangar viewer. On an idle console
start OpenFrameSurface5BProducer.elf, then Hangar RT within 45 seconds.
Preserve and move the exclusive report /data/openframe/surface5b-producer.txt
before repeating. The temporary file is /data/openframe/surface5b-pages
and the named object is /openframe-surface5b. Do not reuse stale objects.
Route 0 runs the ordinary standalone matrix and is excluded from the
external measurements. Stage/error values identify open (1), truncate (2),
stat (3), layout (4), mapping (5) and header (6). A skipped route also
prints 0/0. Check the selected route and both completion logs.

## PS5 Slim 13.60

The initial private read/write design failed with errno 13 on both opens
from the title. The read-only revision selected named shared memory
(route 5). File fallback was tested on Linux only. The producer published
121 frames and confirmed release. Three VideoOut slots received 81/80/80
confirmed flips including priming, with 240 retirements and confirmed blank.
Both processes exited. All 120 midpoints differed from both real inputs
and their mean on the sampled grid. Last real and generated signatures
matched Lab 4 (39618f35 and 2f273120).

| Metric | Lab 4 | Lab 5 |
|---|---:|---:|
| Real / generated / held | 120 / 120 / 0 | 120 / 120 / 0 |
| FPS over 4.020679 seconds | 59.691 | 59.691 |
| Late display intervals | 1 | 1 |
| Input preparation p95 (ms) | 4.894 | 1.984 |
| Midpoint p95 (ms) | 8.302 | 8.252 |
| Local readiness to real flip median (ms) | 53.963 | 34.487 |
| Local readiness to real flip p95 (ms) | 54.356 | 34.629 |
| Worker blocked count | 118 | 0 |

The first new request follows the priming flip. Later requests are due
13.683 ms after the preceding midpoint flip, allowing about 3 ms before
the next real flip. This changes the scheduling baseline for worker
lateness. Request start to real flip was 36.261 ms median and 36.348 ms
p95. These are application timings, not controller-to-panel latency.
Both transport and scheduling changed between single short runs.
The demo substitutes synthetic input for scene rendering. There is no
cross-process GPU import or third-party game integration.
