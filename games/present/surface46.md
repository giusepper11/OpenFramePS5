# Surface Lab 46 — PS5 VideoOut PQ diagnostic

Use the [viewer prerequisites](viewers.md#reproduction) and a fresh output
directory with only surface 46 enabled. Leave OF_NGP_KIT and OF_HDR_PACKS
unset. The Hangar slot supplies the package identity. The diagnostic
does not load the scene or run frame generation.

```sh
bash games/present/check.sh
OF_SURFACE46=1 bash games/present/package_viewer.sh hangar \
    "$PS5_VULKAN" "$SCENE_BIN" "$CREDITS_DIR" "$NEW_OUTPUT_DIR"
```

Back up the idle title, verify installation by readback, monitor before
launch and verify normal exit before restoring the original by SHA-256.
Use an HDR display and the console's On When Supported setting for a
follow-up display check. No system settings are changed by the probe.

The title declares attribute bit 0x20000000. The experimental 10-bit
token 0x8100070422000000 follows a public [PS5 run](https://github.com/bizkut/SavageWindRecomp/blob/6fd1a72d4ec6fdbde8b36485ca128a112a1f3ac7/ps5/evidence/m7/ab-hdr-on.klog).
The second 32-bit output status field is interpreted using community
[HDR on/off observations](https://github.com/bizkut/SavageWindRecomp/blob/6fd1a72d4ec6fdbde8b36485ca128a112a1f3ac7/ps5/FINDINGS.md).
An unavailable or non-HDR startup status skips presentation. Each frame
uses full tiles of neutral PQ codes for 0, 1, 10, 100 and 203 cd/m²,
held for eight seconds, then shown in reverse order for eight seconds.
These values describe the synthetic input. The host test checks the
packed samples against ST 2084 and checks the end sentinel.

## PS5 observation

One physical run registered two 3840×2160 buffers with 32 MiB stride.
Open, registration and both post-flip queries returned zero with
resolution 2 and dynamic range 2. Flip tags 4601 and 4602 were confirmed,
followed by a confirmed blank, resource release and normal process exit.
The restored Hangar image matched its backup.

HDR was already reported on open. The run does not establish an SDR-to-HDR
transition, HDMI metadata, signal bit depth, panel luminance or color
accuracy. Neutral bands cannot distinguish red and blue channel order.
Check the sink's signal information and colored reference patches before
using the format for scene rendering.
