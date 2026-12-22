# Completed color frame source

## Reference review

FGNG is a separate GPL-3.0-or-later project. The following behavioral
observations refer to its lsfg4 commit
[818e3108](https://github.com/Swordpdf/ps5-fgng/tree/818e3108fc49ed38324f4fdb3623a7db08ff30a0).
No FGNG code or proprietary LSFG assets are included in this change.

| File | Observed responsibility | OpenFrame implication |
|---|---|---|
| [core/regstub.c](https://github.com/Swordpdf/ps5-fgng/blob/818e3108fc49ed38324f4fdb3623a7db08ff30a0/core/regstub.c) | Tracks video buffers and presentation resources in its supported title. | Take surface ownership and layout as explicit producer contracts. |
| [core/show.c](https://github.com/Swordpdf/ps5-fgng/blob/818e3108fc49ed38324f4fdb3623a7db08ff30a0/core/show.c) | Coordinates real frame boundaries and display timing. It relies on a title-specific buffer arrangement. | Pair completed frame IDs instead of assuming a fixed title or buffer index. |
| [core/pack.c](https://github.com/Swordpdf/ps5-fgng/blob/818e3108fc49ed38324f4fdb3623a7db08ff30a0/core/pack.c#L449-L509) | Passes previous/current color image descriptors and output images to the graph in the game's graphics context. Resets history on missed frames or encoding changes. | Define immutable color leases with format and continuity metadata. |
| [gpu/ng_graph.c](https://github.com/Swordpdf/ps5-fgng/blob/818e3108fc49ed38324f4fdb3623a7db08ff30a0/gpu/ng_graph.c#L395-L471) | Consumes the descriptors, prepares history and records the generation graph. | Keep the consumer separate from acquisition. |

The LSFG path receives finished color frames; it does not require engine motion
vectors or depth. FGNG's public documentation does not establish an independent
RAGE frame export API or a shared ABI between the game's native AGC context and
OpenFrame's Vulkan context. A display event alone does not establish GPU
completion, image layout or permission to read a surface.

## Scope

The portable source accepts completed color surfaces explicitly supplied by a
cooperating renderer in its own graphics session. It carries metadata and
retains leases. It does not discover surfaces, map addresses, submit GPU work,
copy pixels, perform interpolation, or control presentation. It does not make
retail games compatible with OpenFrame. Its purpose is to test the contract
independently of any frame generation algorithm.

Include `<openframe/openframe.h>`. Initialize a versioned
`of_source_config` with a nonzero view and callbacks. Initialize the source
pointer to NULL and call `of_source_create`.

The producer offers an `of_completed_color` with a nonzero real ID,
dimensions, format, transfer, layout identity and surface, the source view, and
a timestamp in microseconds. Supply only a final color resource that the
consumer is permitted to read. A layout identity is a producer-defined,
nonzero compatibility tag, not an address or a native format translation.
Format and transfer are descriptive; metadata acceptance does not validate
device compatibility, HDR fidelity, sampling support, or pixel content.

The producer's acquire callback must establish completion, visibility and a
read-only lease before returning OK. A pending or rejected callback retains no
resource. Check native fences and barriers in the renderer, not in the
portable source. The release callback makes a leased surface reusable only
after all consumer access has retired. The producer must honor this lease.
The same numerical handle used as the current surface cannot identify two
distinct retained frames; aliases are the producer's responsibility.

| Result from offer | Meaning |
|---|---|
| WARMUP | One retained frame; no pair. Output remains unchanged. |
| PAIR | Two retained, consecutive frames; output is valid until finish. |
| PENDING | Producer has not confirmed readiness; retry later. No mutation. |
| BUSY | A pair is outstanding. Retire it before offering another. |
| INVALID / UNSUPPORTED / UNAVAILABLE | No new frame accepted; preserve history and original rendering. |

A skipped ID or extent, format, transfer or layout change retains the new
frame only. Reject non-increasing IDs and timestamps; call reset before a
new timeline, scene cut or view generation. A view mismatch is invalid.
Use finish only after the consumer's actual completion (or discard of an
unsubmitted recording). Finish with keep_current=1 releases the older lease;
keep_current=0 releases both. Reset and destroy return BUSY while a pair is
outstanding; they never force release or wait for GPU work.

Serialize all operations on one producer thread or equivalent external
synchronization. Callbacks must not reenter the source. The producer remains
responsible for the original display path and input. Do not return pointers
to transient producer descriptors; the source copies descriptors, not pixels.

## Validation

The host C test uses two or three application-owned CPU surfaces with
deterministic color bytes. It verifies that two distinct frame IDs refer to
their expected pixels while held, retains both through use, checks pending
readiness, releases only on completion, tests reuse after retirement, resets
for discontinuities, rejects invalid descriptors and confirms balanced
acquisition and release. It also passes the pair to the existing color-only
planner without generating any image.

This is a synthetic CPU proof of the acquisition contract. No GPU submission,
VideoOut operation or PS5 hardware test is performed. The next authorized
hardware experiment is a cooperating homebrew renderer supplying two known
color surfaces after its own GPU completion, with producer-controlled
readback and presentation. Keep that validation separate from the portable API.
