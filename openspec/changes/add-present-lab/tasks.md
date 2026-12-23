## 1. Presentation

- [x] 1.1 Test the synthetic sequence, tile addresses and pending flip guard.
- [x] 1.2 Package the PS5 title and verify the extracted image.
- [x] 1.3 Measure automatic phases on PS5 and document limits.
- [ ] 1.4 Confirm visible frame order and manual transitions with external capture.

## 2. Independent producer

- [x] 2.1 Run the source clock on a worker with two leased Vulkan buffers.
- [x] 2.2 Dispatch and fence a pixel blend into imported VideoOut slots.
- [x] 2.3 Exercise delayed consumption, full output comparisons and worker cancellation on host Vulkan.
- [x] 2.4 Record source and presentation timing for all six automatic phases on PS5.

## 3. GPU scene comparison

- [x] 3.1 Add two independent GPU scene shaders and a shared color-only presenter.
- [x] 3.2 Compare direct output, buffered X2 and paced X2 with fresh history.
- [x] 3.3 Verify both producers against a scalar blend on host Vulkan.
- [x] 3.4 Record all 18 phases and compare paced and buffered age percentiles on PS5.

## 4. Viewer integration

- [x] 4.1 Borrow the renderer device and export only final BGRA8 color.
- [x] 4.2 Build separate Hangar RT and Sponza viewer lab images.
- [x] 4.3 Compare all visible pixels against scalar results in both host viewers.
- [x] 4.4 Verify the log parser rejects partial runs, frozen frames and incorrect counts.
- [x] 4.5 Collect both automatic PS5 runs and check process exits.

## 5. Optional LSFG 4.0 viewer graph

- [x] 5.1 Verify the private graph, binding order and SPIR-V inventory.
- [x] 5.2 Replay both states in Vulkan with final color only.
- [x] 5.3 Check consecutive pairs, reset signatures and original host paths.
- [x] 5.4 Validate build 5 telemetry and record both PS5 runs.

## 6. Portable Flow 33 policy

- [x] 6.1 Share timing and recovery decisions between Hangar RT and Sponza.
- [x] 6.2 Test sequencing, synthetic delays and recovery on the host.
- [x] 6.3 Validate Sponza telemetry and compare fixed and adaptive PS5 runs.

## 7. Standalone pacing API

- [x] 7.1 Install the C99 header and document integration with a presenter.
- [x] 7.2 Test independent streams, invalid ordering, reseeding and sustained recovery.
- [x] 7.3 Validate Lab 18 on Sponza with the public scheduler.

## 8. GPU interpolation API

- [x] 8.1 Install the callback interface and document resource lifetimes.
- [x] 8.2 Test descriptor rejection, pending work, history resets and backend failures.
- [x] 8.3 Verify midpoint completions and history seeds on Sponza after Direct recovery.

## 9. Unified frame generation

- [x] 9.1 Install the combined interface and document the display confirmation order.
- [x] 9.2 Exercise X2, Direct recovery, invalid ordering and failed GPU work in C99.
- [x] 9.3 Cross-check submitted and displayed counts on the PS5.

## 10. Vulkan adapter and cooperative sources

- [x] 10.1 Validate typed Vulkan descriptors and exercise the adapter with Sponza.
- [x] 10.2 Run Drift Gate independently and deliver its final color through a callback.
- [x] 10.3 Check application-clock capture, source signatures and recovery on PS5.

## 11. Adaptive load and display modes

- [x] 11.1 Test Flow selection boundaries, invalid input and hysteresis.
- [x] 11.2 Exercise native and scaled Sponza sources on host Vulkan.
- [x] 11.3 Validate automatic transitions and six size/cadence combinations on PS5.

## 12. Fractional replay

- [x] 12.1 Exercise X2, X3 and X4 graph history and multiplier guards on host Vulkan.
- [x] 12.2 Validate ordered fractions, counts and handoff telemetry with synthetic tests.
- [x] 12.3 Measure Sponza output cadence and real frame latency on PS5.

## 13. Fractional image quality

- [x] 13.1 Test weighted blend errors, visibility masks and endpoint echoes.
- [x] 13.2 Reject incomplete reference grids and mismatched half-step replays.
- [x] 13.3 Compare six Sponza windows on PS5 and report per-fraction results.

## 14. X2 occlusion and endpoint echoes

- [x] 14.1 Compare tiled and linear output and verify the synthetic moving edge on host Vulkan.
- [x] 14.2 Reject non-X2 logs, reordered filters and changed reference or endpoint measurements.
- [x] 14.3 Report matched PS5 windows for baseline, edge, background and patch correction.

## 15. X2 latency and flip feedback

- [x] 15.1 Test producer offset bounds, late interval priority and the queue wait thresholds.
- [x] 15.2 Validate fixed offsets, feedback windows and replay consistency with synthetic telemetry.
- [x] 15.3 Compare timing and late intervals for matched X2 replays on PS5.

## 16. Variable source cadence in X2

- [x] 16.1 Implement absolute synthetic deadlines and test publication gap thresholds.
- [x] 16.2 Validate window order, X2 history, interval counts and recovery telemetry.
- [x] 16.3 Measure both schedules on PS5 and compare return-to-30 windows.

## 17. Native AGC SDK profiles

- [x] 17.1 Support 1080p, 1440p and UHD SDR and HDR graphs with matching surface validation and history reset.
- [x] 17.2 Test all six profiles and both HDR input layouts with synthetic host descriptors.
- [ ] 17.3 Verify output color, edges, frame pacing and profile transitions on PS5 for the new profiles.

## 18. AGC 0.3 profile budgets and telemetry

- [x] 18.1 Query profile requirements and enforce fixed-session budgets without changing the flexible entry point.
- [x] 18.2 Specify full-range SDR and expose GPU list timestamps and allocation counters.
- [x] 18.3 Build the standalone 1080p SDR cooperating renderer and test the window analyzer with synthetic logs.
- [x] 18.4 Measure 30-to-60 cadence, image samples and recovery on PS5.

## 19. Reduce 1080p SDR real-list time

- [x] 19.1 Test internal compute dependencies and separate independent motion scratch images.
- [x] 19.2 Compare two windows per variant on PS5, including timing tails and confirmed flips.
- [x] 19.3 Compare full midpoint fingerprints for motion, HUD, gradients, color and a cut.

## 20. Compare 1080p SDR Flow 50

- [x] 20.1 Build and validate the Flow 50 graph with independent scratch storage and local acquires.
- [x] 20.2 Test profile selection, unsupported configurations, memory and history resets.
- [x] 20.3 Compare timing, confirmed cadence and sampled midpoint quality at two speeds on PS5.

## 21. Compare 3D scenes and tiled profiles

- [x] 21.1 Compare 1080p SDR Flow 33 and 50 with rendered half steps in Hangar RT and Sponza.
- [x] 21.2 Extend independent scratch, internal alignment and local acquires across Flow 33 profiles.
- [x] 21.3 Measure tiled SDR and HDR generation and confirmed cadence at each supported resolution on PS5.
