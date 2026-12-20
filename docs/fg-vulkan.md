# OpenFrame embedded frame generation

Use this recorder when a Vulkan renderer already owns its queue, presentation and HUD. It records a Compact resolve, optical flow and forward-depth interpolation into a primary command buffer. The result on a valid pair is one linear RGBA16F midpoint at the processing size. The application supplies the real endpoints and controls scaling, composition and scheduling. The separate paired Compact API remains available for applications that need tiled UHD display slots.

## Integrate

Compile C99 with `-DOF_ENABLE_RADV -I<prefix>/include`. Include `openframe/fg_vulkan.h` and link the matching `lib/libopenframe-fg.a` after consumer objects, with the target C and math runtime. Supply Vulkan headers and a device resolver. The target archive contains no driver. Match the SDK version and ABI used by the renderer. See examples/fg_vulkan.c for a minimal adapter and examples/test_fg_embedded.c in the distribution for a complete Linux Vulkan consumer.

1. Populate of_fsr_radv_device with OF_FSR_VERSION, sizeof the descriptor, instance, physical and logical device and vkGetInstanceProcAddr. Use a Vulkan 1.2 compute queue supporting transfer operations, shaderStorageImageExtendedFormats, storage and sampled image formats required by the AMD kernels. The recorder uses classic pipeline barriers. No swapchain or external host memory extension is required.
2. Select 1920×1080 or 1280×720 in of_fg_config. Set borrow_inputs when the renderer has suitable current and previous views. Call of_fg_required once per profile during setup. It queries temporary unbound objects without allocating backing memory or compiling pipelines. Zero means failure. Compare this total with the application allowance and of_fg_budget() (256 MiB). Set config.budget to a positive limit up to that ceiling and call of_fg_create_ex. The shorter of_fg_create defaults to 1080p with GPU copies.
3. Transition every supplied single-sample image to GENERAL and make producer writes visible. Use the same device and queue family for all resources. Transfer ownership and synchronize across queues in the host if needed. Provide single-level 2D color-aspect views at mip zero, layer zero, matching the context extent. Never alias output with inputs. The SDK cannot inspect the provenance, usage flags, formats or extents of opaque handles.
4. Outside a render pass call of_fg_record with the recording primary command buffer. Pass non-null error and generated output pointers. The function changes compute bindings. Restore the host's bindings afterwards. The SDK neither ends nor submits commands. It records memory barriers around the passes. The host supplies subsequent layout changes and dependencies for its consumers.
5. A successful call with generated equal to one schedules a midpoint for this pair. Consume it before the current real endpoint. On first use and reset the output is scratch. Ignore it and show the real frame. Keep the UI separate. A reset is required on cuts, skipped endpoints and discontinuities.
6. Submit exactly once. Keep the context, device, command buffer, images, memory and views alive until the host observes completion through a fence or timeline. Then call of_fg_complete once, including after resets. The SDK trusts this signal and rotates history without querying the GPU. Only one recording per context may be outstanding. Retire display reads separately before reusing the output. Serialize host access to each context.
7. Retire work before of_fg_destroy. A rejected input or pending call leaves history unchanged. A partial recording failure requires discarding the command buffer and recreating the context. If a valid recording is abandoned, discard its commands and destroy the context without committing. Never commit a failed submission. On resolution change retire and recreate the context. Account for overlap if prebuilding a second one.

## Image contract

| Field | Format | Requirements |
|---|---|---|
| front | RGBA32F | Linear SDR scene color storage view before UI |
| reactive_view | R32F | Storage view, reactive mask in [0,1], zero for opaque controls |
| output, output_view | RGBA16F | Same host image and view, storage, sampled and transfer destination usage. Add transfer source for readback tests |
| depth, motion | R32F, RG32F | Copy mode only. Images with transfer source usage |
| depth_view, motion_view | R32F, RG32F | Borrow mode only. Current storage and sampled views |
| previous_depth_view | R32F | Borrow mode only. Prior real depth storage view. May equal current on reset |

Use forward device depth with a 0.05 near plane. Supply far_plane, tangent of half the vertical FOV, elapsed real-frame seconds and jitter in render pixels (positive right and down). Motion is previous minus current in pixels with projection jitter removed. Convert reversed depth, normalized velocity, HDR or packed formats before recording. For dynamic host resolutions, select a stable processing extent or recreate the context at a supported boundary.

## Optional resolved views and layer correction

After successful recording, call of_fg_pending_views with two distinct output pointers to obtain read-only previous and current RGBA16F storage views. Both are in GENERAL. The previous view is null on the first frame or a cut. Record dependent presentation work in the same submission before signaling completion. These views belong to the SDK and expire at of_fg_complete. Avoid retaining descriptor bindings across recordings.

For renderers with foreground layers, use of_fg_required_layered, of_fg_create_layered and of_fg_record_layered together with borrow_inputs enabled. Supply two extra storage views in GENERAL, RGBA16F rear RGB and coverage, and RGBA32F rear motion XY, depth Z and front opacity W. The SDK accounts for two R32_UINT maps and reads the supplied prior depth. A plain recorder rejects a layered context and vice versa. This path preserves the original structure layouts.

## Accounting and ownership

of_fg_peak reports requested sizes for live SDK-owned images and buffers at high water. The optional allocate/release pair can suballocate VkDeviceMemory. Honor the requested memory type, alignment, size, resource class and bufferImageGranularity, and retain the callback state through destruction. A successful callback returns memory and a binding offset. Each successful allocation has a matching release using the same handle and offset. Padding, heap fragmentation, pipelines, driver memory, allocator metadata and host images are outside the query and budget. The 1080p RGBA16F output alone is 15.82 MiB before padding. Borrowing previous depth is most useful when the renderer already retains it.

## Reproduce from the source tree

Prepare the pinned shader inventory as described in docs/compact.md. Run from the repository root with Bash, Python 3, glslangValidator, SPIR-V Tools and Vulkan headers. Use the prepared PS5_Vulkan checkout and LLVM 18 for the target. Use a different prefix per platform.

```sh
bash tools/build_compact.sh --embedded build/native-check/inventory.h build/fg-host
bash tests/ps5/check_fg_embedded.sh build/fg-host
PS5_VULKAN=/path/to/PS5_Vulkan bash tools/package_fg.sh \
    build/native-check/inventory.h /path/to/FidelityFX-SDK build/OpenFrame-FG-PS5.zip
```

The Linux test uses synthetic images and host-only readbacks to compare both modes. The PS5 package check performs a relocatable cross-link against the installed headers. Neither establishes console frame rate or compatibility with an external title.
