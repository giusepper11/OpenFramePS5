# Surface Lab 4

The cooperative producer and presenter run in separate processes. Only
the presenter owns VideoOut and executes LSFG 4.0 NGP1 flow 50. This lab
uses trusted local programs, synthetic console frames and a fixed
1920 × 1080 BGRA8 layout. Do not use it for private content. The loopback
protocol has no authentication.

## Protocol and ownership

The producer exclusively creates a file with two 10 MiB slots and waits
up to 60 seconds for one connection on 127.0.0.1 port 39174. The consumer
selects a route and count. Both validate monotonically increasing requests
and fixed sizes. The producer waits for its render fence (Vulkan path),
publishes the generation with release ordering and sends a sampled
signature. Shared readers acquire that generation. Each new request
permits reuse of the slot two frames back only after the preceding
midpoint has finished reading it. The presenter completes GPU work
before the final receipt. Each process releases its own resources.
No device handle, virtual address or GPU semaphore crosses the socket.
The protocol uses CPU waits, not cross-device Vulkan synchronization.

| Route | Input path |
|---|---|
| 0 | No producer connection. Run the original viewer matrix. |
| 1 | Read-only shared file mapping copied to local Vulkan history. |
| 2 | Local TCP pixels received into mapped Vulkan history. |
| 3 | Linux only. Both Vulkan processes independently import the same file pages using coherent host-visible memory. |

Only the Linux test uses direct import for history. The PS5 build keeps
GPU access within the viewer's own allocations. The host test relies on
the driver's host-pointer support and page alignment. It does not prove
interop on other Vulkan implementations. The input image-to-buffer copy,
GPU conversion and tiled output remain.

## Reproduction

From the project root with the [private viewer prerequisites](lsfg4.md#private-reproduction)
and an unused loopback port, run the tests sequentially on Linux.

```sh
bash games/present/check_transport.sh
bash games/present/check_bridge.sh /path/to/hangar/scene.bin
```

The first test checks all pixels of three synthetic frames on each copy
route, including an isolated working directory for TCP, out-of-order
requests, early finish and cleanup. The second renders three Hangar frames
in one Vulkan process. A second Vulkan process imports the two slots,
runs LSFG twice and checks all five tiled outputs against linear history
or the linear NGP reference. Host signatures in order were cf370dfc,
dcc31de2, 187a2536, bbffd23d and 791b3536.

For the console, set OF_NGP_KIT as above and build the producer and viewer
with the [viewer packaging prerequisites](viewers.md#reproduction).

```sh
"$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c99 -O2 -Wall -Wextra -Werror \
  -DBR_PRODUCER games/present/bridge.c -o Surface4Producer.elf
OF_SURFACE4=1 bash games/present/package_viewer.sh hangar \
  "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
```

Use an idle console. Preserve the previous viewer first. Start the
producer before Hangar RT. The producer uses /data/openframe/surface4-pages
and exclusively creates surface4-producer.txt there in the parent directory.
Preserve and move the previous report before another run. A stale pages
file prevents startup. Check the surface=4 route marker and producer
receipt together. The short run uses three buffers and Paced X2 only.
The ordinary 18-phase analyzer applies only to standalone runs.

## PS5 Slim 13.60, one short run

The Hangar viewer received synthetic pixels from the producer ELF via
route 2. No usable shared mapping was obtained. This run did not log
which file operation failed. It does not establish that the console
generally lacks shared memory. The synthetic run replaces Hangar scene
rendering and cannot estimate performance under game rendering load.

| Measurement | Result |
|---|---:|
| Inputs including priming frame | 121 |
| Measured real / generated / held | 120 / 120 / 0 |
| Elapsed / confirmed rate | 4.020679 s / 59.691 FPS |
| Interval p95 / p99 | 16.687 / 16.691 ms |
| Midpoint p95 including fence wait | 8.302 ms |
| Late output intervals / timestamp fallbacks | 1 / 0 |
| Producer blocked / late counts | 118 / 120 |
| Real frame age p50 / p95 at flip | 53.963 / 54.356 ms |
| Slot confirmations / retired | 81, 80, 80 / 240 |

All 120 generated frames differed from A, B and their average on the
48-point grid. Last real signature 39618f35 matched the input formula.
Last midpoint signature was 2f273120. The final blank was confirmed,
the producer reported 121 frames and released=1, and both processes
exited. Frame age starts at local input readiness. It excludes upstream
work and is not a measurement of controller-to-panel latency. The
producer's deadline metric is distinct from late VideoOut intervals.
