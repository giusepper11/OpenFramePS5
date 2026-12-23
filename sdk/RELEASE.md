# OpenFrame 0.4.0 · Experimental preview

OpenFrame now accepts completed color frames from a cooperating renderer.
The portable C99 source retains image leases. An optional AGC adapter
coordinates those leases with fixed 1080p SDR Flow 33 X2 history. The
native SDK retains ABI 1.

## PS5 results

Hangar RT sustained **29.97 real FPS and 59.94 displayed FPS** across
9,000 generated pairs in 300.30 seconds on PS5 firmware 13.60.

- GPU generation measured 2.708 ms mean, 2.718 ms p95 and 2.738 ms maximum.
- All 9,001 acquisitions were released. No missed display deadlines,
  bypasses or timestamp fallbacks were recorded in the sustained X2 window.
- The measured increase was 24 MiB for SDK storage and one midpoint.
  The renderer kept its existing scanout buffers and color conversion.

This result covers two explicitly supplied inputs in a cooperating
homebrew renderer. It does not establish compatibility with other
applications. ViceTuner was not involved.

See the [engineering handoff and measurements](https://github.com/giusepper11/OpenFramePS5/blob/v0.4.0/docs/handoff-0.4.md)
and the [SDK integration guide](https://github.com/giusepper11/OpenFramePS5/blob/v0.4.0/sdk/README.md).

## Download

Verify the attached source ZIP with SHA256SUMS.txt. The optional native
component is GPL-3.0-or-later. The portable library remains MIT.
Building AGC requires pinned tools and locally prepared shader inputs.
The ZIP excludes private packs, binaries, console images and scene assets.
