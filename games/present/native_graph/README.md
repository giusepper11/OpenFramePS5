# Native graph recording experiment

This isolated GPL-3.0-or-later experiment links the graph and GPU word
encoder from the [pinned FGNG checkout](https://github.com/Swordpdf/ps5-fgng/tree/818e3108fc49ed38324f4fdb3623a7db08ff30a0).
It does not copy that code into the MIT library. The graph pack and its
proprietary shader data are external and must not be committed.
[GNU GPL version 3](COPYING)

The recorder emits native graph command words for one completed frame at
a time. It allows one outstanding recording, commits history only after
the caller confirms GPU completion, rejects gaps, and forces a fresh graph
placement and cleared work images after reset, an abandoned submission or a
failed emission. Abandon only after draining possibly submitted GPU work. The
caller owns synchronization, surface validation, device-visible addresses,
submission, retirement and presentation. In particular, the recorder does
not make CPU writes visible to the GPU or ensure image allocations do not
overlap.

## PS5 hardware candidate

`hardware.c` is a standalone, experimental client of that recorder. It
allocates direct GPU-visible memory, initializes AGC and submits the native
command stream through `sceAgcDriverSubmitDcb`, waits for a GPU completion
marker, then registers its own three tiled buffers with VideoOut. It creates
two synthetic 4K frames with a moving square and alternates them as inputs.
The test generates 90 midpoints, confirms 180 subsequent flips, and compares
sampled midpoint output after a reset and fresh seed. It rejects a display
interval longer than 25.025 ms. It holds resources on a submission failure
or a flip timeout, and confirms a blank flip before unregistering.

This is AGC native submission, not the PS4-compatible GNM interface. Two
precomputed synthetic inputs do not establish sustained 30-to-60 performance
alongside a live renderer, the correctness of every pixel, or behavior on a
scene cut. The sampled differences do not prove image quality. The program requires an environment in which
`sceAgcInit` and VideoOut can be used by its own executable; a payload
loaded into another application has not been established to satisfy that
contract. A display or GPU timeout can leave work in flight; no cleanup of
those mappings is attempted by the test.

### PS5 Slim observation

On firmware 13.60, the final test generated 90 synthetic midpoints and
confirmed 180 flips in 3.003002 seconds (59.94 confirmed flips/s). The
largest observed interval was 17.007 ms; none exceeded 25.025 ms. The largest
record-to-completion time among the 89 generated pairs inside that measured
interval was 10.819 ms. This is CPU elapsed time including recording, cache
operations, submission and waiting, not an isolated GPU timestamp. The first
pair was generated before the timed interval. Reset and replay produced the
same sampled output as the first pair, and the application confirmed a blank
flip and exited through the system. These are application-side flip
confirmations, not panel latency measurements.

The 960x540-per-frame readback shows the square between its endpoints. Its
sampled horizontal center is 237.0 pixels in A, 245.753 in the midpoint and
253.0 in B. The synthetic capture also shows visible grid-like artifacts in
the static background. Two earlier runs of the same inputs produced the same
capture hash. This is a controlled diagnostic, not proof of motion quality or
compatibility with a renderer-owned live surface.

To build, additionally set `PS5_PAYLOAD_SDK`, `PS5_PLATFORM_INCLUDE`
(the directory containing `ps5platform/`), and `AGC_STUB_DIR` (the link
stubs for `libSceAgc` and `libSceAgcDriver`), `PS5_PIE_SCRIPT` (the title
linker script), `PS5_APP_CRT` (the native title startup object), and
`PS5_FP_SOURCE` (the platform floating-point source). Run
`bash games/present/native_graph/build_hardware.sh <fresh-output-directory>`.
The ELF reads a user-supplied pack at `/data/openframe/lsfg4.ngp`. Do not
distribute the pack or proprietary shaders with the ELF. The test links
GPL-3.0-or-later FGNG code and is a separate GPL program.

For a host control, run `bash games/present/native_graph/test_hardware.sh
<output-directory>` with `NGP_PACK`, `FGNG_SOURCE`, and
`PS5_PLATFORM_INCLUDE` set. Its platform simulates submission, output pixels
and flip confirmations. It checks ordering and the response to submission
failure, GPU timeout, flip timeout and a late interval.

`check.c` is a separate synthetic command-recording test. Its GPU addresses are
invented and its completion signals are simulated. It never submits a
command or generates an image. Do not run its command words on a GPU.

Set `FGNG_SOURCE` to the reference checkout and `NGP_PACK` to an authorized
private pack, and use `bash games/present/native_graph/check.sh`. The ELF
cross-built by that script is only a command-recording diagnostic, not the
hardware candidate above.
