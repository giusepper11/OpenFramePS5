# Present Lab

## ADDED Requirements

### Requirement: Synthetic VideoOut presentation

The diagnostic SHALL exercise its own double, triple and quadruple buffered
sessions with one pending flip at a time and separate real, hold and midpoint
counts. It SHALL leave the public SDK independent of the diagnostic.

#### Scenario: Automatic comparison

- **WHEN** a session starts without controller input
- **THEN** each phase seeds history with a new real endpoint
- **AND** the direct reference presents 120 real frames followed by separate buffered and paced phases with 120 midpoint/real pairs each
- **AND** each confirmation advances the slot modulo the registered count

#### Scenario: Unexpected confirmation

- **WHEN** an unrelated flip tag arrives
- **THEN** the planner keeps the outstanding frame and refuses another submission
- **AND** a timeout ends the run without releasing the outstanding mapping

#### Scenario: Toggle during a pair

- **WHEN** the requested mode changes between a midpoint or hold and its endpoint
- **THEN** the endpoint completes the pair before the next mode takes effect

### Requirement: Independent producer and GPU history

The producer SHALL use absolute 30000/1001 Hz deadlines. It SHALL retain both
source slots until the GPU has completed the last read of each endpoint.

#### Scenario: Consumer stall

- **WHEN** the next source deadline arrives while the required slot is held
- **THEN** the producer waits without overwriting either frame
- **AND** records the blocked deadline without shifting the clock origin

#### Scenario: GPU blend

- **WHEN** X2 presents a midpoint
- **THEN** compute averages each pair of BGRA channels with integer floor rounding
- **AND** the presenter waits for its fence and checks marker and bar samples before flipping

#### Scenario: Fence timeout

- **WHEN** a submitted dispatch cannot be confirmed
- **THEN** the session stops without explicitly freeing potentially active mappings

### Requirement: Color-only GPU producers

Both GPU scenes SHALL supply the same final tiled BGRA8 color contract.
The presentation pass SHALL take only two color inputs and an output slot.

#### Scenario: Reference and paced presentation

- **WHEN** each scene runs at 30000/1001 Hz
- **THEN** direct mode submits every endpoint without waiting for the next one
- **AND** buffered X2 waits for B before presenting the initial A
- **AND** paced X2 starts with a fixed seed delay and waits for B before computing MID
- **AND** each phase reports age from source fence completion to real flip confirmation

#### Scenario: Phase transition

- **WHEN** a phase ends with a slot still on display
- **THEN** the next phase starts on its successor with fresh history and distinct tags

### Requirement: Final-color viewer integration

The optional Hangar RT and Sponza builds SHALL feed only the completed SDR
color attachment to the Present Lab. Depth, motion, masks and camera state
SHALL remain outside the presentation shader.

#### Scenario: Viewer endpoint and midpoint

- **WHEN** the scene render pass ends
- **THEN** the renderer copies its final BGRA8 attachment to the leased history buffer
- **AND** the shared presenter waits for completion and converts the linear pixel order to tiled output
- **AND** grid checks precede the diagnostic HUD and flip

#### Scenario: Mismatched output

- **WHEN** a sampled output channel differs from the expected copy, integer average or generated sample
- **THEN** presentation stops before submitting that output

### Requirement: Private NGP replay

An opt-in viewer build SHALL verify the pinned NGP1 graph and matching shader
inventory at build time and SHALL use the same Vulkan executor in both viewers.

#### Scenario: Consecutive pairs

- **WHEN** X2 consumes a new pair of final colors
- **THEN** the executor seeds missing history, alternates states once per new real frame and dispatches ADDED at phase 0.5
- **AND** the presenter copies the generated midpoint into the display slot

#### Scenario: Discontinuity

- **WHEN** history is invalidated or the pair is discontinuous
- **THEN** the next pair clears the graph and processes both endpoints before generating a midpoint

#### Scenario: Unknown inputs

- **WHEN** the pack, shader order or module inventory fails verification
- **THEN** the private build fails before embedding the graph

### Requirement: Portable Flow 33 scheduling

Hangar RT and Sponza SHALL use the same renderer-independent timing and
recovery policy in the integrated Flow 33 experiment.

#### Scenario: Invalid sequence

- **WHEN** an input skips a sequence number or arrives before its required midpoint callback, or a midpoint is duplicated
- **THEN** the policy rejects the call without advancing its state

#### Scenario: Sustained producer delays

- **WHEN** two consecutive producer durations reach or exceed 24 ms in automatic mode
- **THEN** the policy selects Direct and skips midpoint scheduling
- **AND** after twelve consecutive durations at or below 18 ms it resumes X2 with fresh timing history

#### Scenario: Isolated producer delays

- **WHEN** every fourth input takes 26 ms and the others take less than 18 ms
- **THEN** the automatic policy remains in X2 on both renderers

### Requirement: Standalone pacing API

The installed SDK SHALL expose a C99 scheduler in openframe/pacing.h
with caller-owned per-stream state and no graphics or lab dependency.

#### Scenario: Independent scheduling

- **WHEN** fixed and adaptive streams receive two consecutive inputs taking at least 24 ms each
- **THEN** the fixed stream continues X2 with a 7500 microsecond midpoint offset
- **AND** the adaptive stream selects Direct for the second input without requiring a midpoint

#### Scenario: Invalid calls

- **WHEN** a caller submits an out-of-order ID, an unexpected midpoint or an invalid reset mode
- **THEN** the call returns zero without consuming an input or changing the pending decision

#### Scenario: Reseeding

- **WHEN** the adapter resets after a discontinuity with a pending midpoint
- **THEN** the scheduler accepts input one again with cleared timing and recovery history

### Requirement: Reusable GPU midpoint interface

The installed C99 interface SHALL accept caller-owned backend callbacks,
source descriptors, recording context and output without a Vulkan dependency.

#### Scenario: Pending pair

- **WHEN** a valid adjacent pair is recorded
- **THEN** the stream rejects another record, reset or close until finish
- **AND** only confirmed GPU success and backend completion advance history

#### Scenario: Invalid descriptors

- **WHEN** an input pair crosses sessions, wraps its sequence or aliases a descriptor
- **THEN** the interface rejects the pair before calling the backend

#### Scenario: Rebuilding history

- **WHEN** the first pair arrives or interpolation resumes after a gap, session change or backend failure
- **THEN** the backend starts with invalidated history and seeds both endpoints
- **AND** successful adjacent pairs reuse the previous endpoint

### Requirement: Unified frame generation

The C99 generation interface SHALL serialize pacing decisions, GPU completion
and display confirmations for a seeded stream.

#### Scenario: X2 display order

- **WHEN** an adjacent source selects X2
- **THEN** one recorded and successfully completed midpoint must be confirmed before the real flip
- **AND** the final pair requires both confirmations even without a next source

#### Scenario: Direct display order

- **WHEN** the timing policy selects Direct
- **THEN** the stream rejects midpoint recording and accepts the real confirmation
- **AND** resuming X2 rebuilds history from the last real source and current input

#### Scenario: Out-of-order calls and recovery

- **WHEN** a source belongs to a different session or arrives before the real confirmation
- **THEN** the stream rejects it without advancing the sequence
- **AND** a failed GPU finish requires a new seed before another input can be accepted

### Requirement: Vulkan source adapter

The installed Vulkan adapter SHALL accept adjacent ready BGRA8 sRGB
storage buffers on the configured device and a distinct output buffer.

#### Scenario: Invalid buffer metadata

- **WHEN** a source has the wrong device, readiness, pitch, format, capacity, session or sequence, or the destination aliases an input or is too small
- **THEN** recording is rejected without invoking the backend or consuming the pending pair

### Requirement: Cooperative final color capture

The presenter SHALL support application-supplied final color with ordered
publication and keep the source independently runnable without Vulkan.

#### Scenario: Deterministic Drift Gate replay

- **WHEN** the application publishes frames at deterministic 30 Hz timestamps
- **THEN** the presenter verifies each real grid against the supplied surface including the seed
- **AND** fixed and adaptive runs agree on the final real grid

#### Scenario: Live application clock

- **WHEN** the producer requests a new application frame using the monotonic clock
- **THEN** the game advances according to elapsed time and publishes its current image
- **AND** the capture rejects duplicate timestamps or sequence numbers and checks the frame count against real confirmations

### Requirement: Load-dependent Flow selection

The selector SHALL use the sum of render and midpoint p95 times to
select at most one step among Flow 25, 33 and 50 per completed window.

#### Scenario: Budget thresholds

- **WHEN** the sum reaches the budget or falls at least 2000 microseconds below it
- **THEN** the next setting steps down or up respectively, saturating at the endpoints
- **AND** intermediate costs retain the current setting

#### Scenario: Invalid timing

- **WHEN** a duration is zero, the budget is at most 2000 microseconds or the profile is unknown
- **THEN** the selector returns zero without requesting a graph change

### Requirement: Source sizes and presentation cadence

The presenter SHALL support 1280×720, 1600×900 and 1920×1080 inputs at
30 or 60 flips per second while retaining a 1920×1080 SDR output.

#### Scenario: Switching modes

- **WHEN** the current phase retires and a supported input size is selected
- **THEN** the source renderer changes its viewport and smaller frames are bilinearly scaled before interpolation
- **AND** the next phase starts with fresh history and measures the confirmed flip cadence

#### Scenario: Invalid mode

- **WHEN** the caller supplies an unsupported size or target rate
- **THEN** the display mode check rejects the request

### Requirement: Fractional replay in the experimental viewer

The Sponza viewer SHALL support an opt-in X2, X3 and X4 comparison
without changing the public X2 generation stream.

#### Scenario: Multiple fractions from one pair

- **WHEN** a pair of adjacent sources is ready at multiplier M
- **THEN** the viewer generates phases 1/M through (M-1)/M in order before displaying the newer real frame
- **AND** it retains the endpoints and advances history only once per new source after seeding
- **AND** it records per-fraction costs, sampled signatures and confirmed presentation timing

#### Scenario: Unsafe multiplier change

- **WHEN** the factor is outside 2 through 4 or a submission or fractional sequence is unfinished
- **THEN** the viewer rejects the change without discarding the active sequence

### Requirement: Fractional reference measurements

The experimental viewer SHALL compare each X2, X3 and X4 generated
frame with a separately rendered Sponza reference at the same time
for both normal and accelerated motion.

#### Scenario: Reference ownership

- **WHEN** the producer prepares an adjacent source pair
- **THEN** it samples intermediate reference renders before publishing the newer endpoint
- **AND** only the two endpoints enter generation
- **AND** the viewer scores the generated output before drawing the diagnostic overlay

#### Scenario: Known visibility changes

- **WHEN** the opaque synthetic panel moves across the reference grid
- **THEN** the viewer counts newly covered and newly revealed samples separately
- **AND** it reports absolute color error against the reference, a phase-weighted blend baseline and an endpoint echo indicator

#### Scenario: Matched midpoint

- **WHEN** X2 and X4 replay the same motion step
- **THEN** analysis rejects a mismatched half-step reference signature, error totals or visibility counts

### Requirement: X2-only correction experiment

The experimental viewer SHALL compare midpoint corrections with an
unmodified X2 baseline at two camera speeds, using identical source
and reference frames for each setting at the same speed.

#### Scenario: Correct a midpoint

- **WHEN** correction is enabled and the generated frame is ready
- **THEN** a compute pass reads only the two real endpoints and its own generated pixel before scoring and display
- **AND** source frames and the independent reference remain unchanged

#### Scenario: Uncertain correspondence

- **WHEN** neither a supported solid edge nor a confident patch match is available
- **THEN** the generated pixel remains unchanged

#### Scenario: Compare measurements

- **WHEN** a log has another multiplier, incorrect filter order or a changed reference signature or blend error at the same speed
- **THEN** analysis rejects the comparison

### Requirement: X2 producer start timing

The experimental viewer SHALL keep X2 generation and confirmed flip
ordering while varying the producer start offset from the preceding
confirmed midpoint.

#### Scenario: Protect the next deadline

- **WHEN** either preceding interval exceeds 25025 microseconds or the midpoint submission waits less than 3000 microseconds for display
- **THEN** feedback reduces the offset by 1500 microseconds down to a minimum of 7500
- **AND** a long queue wait during a late interval cannot increase the offset

#### Scenario: Use available time

- **WHEN** feedback starts after the first midpoint
- **THEN** the offset begins at 16000 microseconds
- **AND** subsequent on-time waits of at least 4000 microseconds increase it by 500 up to 20000
- **AND** on-time waits in the interval from 3000 inclusive to 4000 exclusive retain the offset

#### Scenario: Matched X2 measurements

- **WHEN** equal-length Sponza windows complete
- **THEN** the analyzer checks real and midpoint signatures, rejects Direct frames and distinguishes late intervals in the first pair from later intervals
- **AND** latency includes producer work through the respective confirmed midpoint and real flips

### Requirement: X2 variable source cadence

The experimental viewer SHALL run matched immediate and spaced X2
replays with a single seed per replay and no Direct transitions.

#### Scenario: Continuous rate changes

- **WHEN** the source steps through nominal 30, 25, 30, 20, 30, 15 and 30 FPS windows
- **THEN** each window contributes 60 consecutive real frames and 60 midpoints
- **AND** history persists across rate changes and each slower window advances deadlines without accumulating wake jitter

#### Scenario: Measured publication gap

- **WHEN** the measured source gap reaches 37 ms
- **THEN** the viewer resets the feedback offset to 16 ms
- **AND** only the spaced replay delays real submission until at least 22 ms after the midpoint for gaps of at least 58.4 ms

#### Scenario: Recovery measurement

- **WHEN** a window ends
- **THEN** the viewer reports the first run of ten pairs with both intervals at most 25025 microseconds or zero if absent
- **AND** analysis checks all 120 intervals per window and reconciles durations with the complete replay

### Requirement: UHD HDR Vulkan diagnostic
The optional Lab 63 profile SHALL generate X2 midpoints with the verified Flow 33 FP16 graph using native 3840×2160 PQ endpoints and scanout.

#### Scenario: Synthetic HDR scene
- **WHEN** two consecutive full-range BT.2020 PQ frames arrive in packed A2R10G10B10
- **THEN** the viewer decodes them to linear FP16 and encodes the generated frame to tiled 10-bit PQ at unchanged resolution
- **AND** the host checks neutral and colored reference patches and compares all visible midpoint pixels against linear storage

#### Scenario: Missing HDR or failed presentation
- **WHEN** the initial output status is unknown or lacks HDR
- **THEN** the diagnostic skips presentation without switching system settings
- **AND** a pending flip prevents release of the display mapping

#### Scenario: Memory accounting
- **WHEN** the graph and both display buffers are ready
- **THEN** the diagnostic reports graph, source history, auxiliary and display bytes separately
- **AND** the tracked peak includes imported scanout memory exactly once

### Requirement: Standalone AGC UHD HDR comparison
The optional Lab 64 diagnostic SHALL use native AGC without linking Vulkan or RADV and preserve the Lab 63 workload and measurement boundaries.

#### Scenario: Native Flow 33 presentation
- **WHEN** the verified 3840×2160 Flow 33 FP16 pack and HDR display are available
- **THEN** the diagnostic renders the same synthetic PQ scene, converts endpoints to linear FP16 and presents alternating real and generated PQ frames
- **AND** it checks the same reference colors, confirms retirement and reports rounded graph, history, command and display allocations

#### Scenario: Comparing captures
- **WHEN** Lab 63 and Lab 64 captures are analyzed
- **THEN** the comparison requires complete HDR status samples, 120 distinct midpoints, 239 intervals, no timestamp fallback, confirmed blank and consistent byte counts
- **AND** sampled real and midpoint signatures are reported separately from elapsed times

### Requirement: Compact native UHD HDR diagnostic
The optional Lab 65 profile SHALL retain two linear FP16 source surfaces and keep total tracked allocations including both display slots within 256 MiB.

#### Scenario: Reusing source and scanout storage
- **WHEN** the real flip retires the midpoint display slot
- **THEN** the two disjoint write-only graph roles may use the retired slot and the final pass shall store packed 10-bit PQ directly
- **AND** source history uses the two graph endpoints without a second packed allocation

#### Scenario: Full-frame verification
- **WHEN** capture mode completes the timed sequence
- **THEN** the last real and generated frames are saved privately outside the measured interval
- **AND** comparison covers all visible pixels in both frames and excludes tile padding

#### Scenario: Synthetic producer pressure
- **WHEN** the stress profile runs without capture
- **THEN** each of three sequences runs 120 pairs with one, four or eight serialized source passes per new endpoint
- **AND** measurements report producer, real and midpoint costs and their combined elapsed work excluding flips

### Requirement: Independent synchronous AGC runtime
The private Lab 66 C99 archive SHALL accept caller-owned UHD linear RGBA16F endpoints and a retired tiled PQ10 output without renderer, Vulkan or VideoOut dependencies.

#### Scenario: Borrowed frame pair
- **WHEN** the caller submits consecutive, GPU-ready endpoints from one session and a disjoint retired output
- **THEN** the runtime seeds once per sequence and records the supplied GPU addresses directly without allocating or copying endpoint or display surfaces
- **AND** a successful return permits the caller to present the output and retire the older endpoint

#### Scenario: Invalid or uncertain ownership
- **WHEN** an input is unready, a range is undersized or overlaps, the sequence breaks or the output has not retired
- **THEN** the runtime rejects the pair before submission
- **AND** uncertain completion after submission prevents resource release or reuse until process teardown

#### Scenario: Lab 67 lifecycle and memory
- **WHEN** the cooperating renderer exercises a rejected budget, reopens the runtime and presents the Lab 65 sequence
- **THEN** the diagnostic reports runtime-owned allocations, renderer resources, borrowed inputs and display memory separately
- **AND** non-display tracked allocations including the inputs and renderer must remain below 192 MiB
- **AND** each phase must have one seed, 120 completed pairs and confirmed release at shutdown

### Requirement: Live UHD HDR scene interoperability
Lab 68 SHALL feed the independent AGC runtime with live 3840×2160 linear BT.2020 FP16 frames from the Hangar RT and Sponza renderers.

#### Scenario: Producer ownership
- **WHEN** a renderer transfers its final color to an alternating imported endpoint
- **THEN** only successful queue completion permits the AGC consumer to read that endpoint
- **AND** a recording failure prevents submission and uncertain queue completion prevents reuse or release

#### Scenario: Console measurements
- **WHEN** the viewer presents 120 real and midpoint pairs
- **THEN** it reports source time including transfer, midpoint time, confirmed flip intervals and sampled PQ values
- **AND** it separates scene allocations from runtime, shared endpoints, conversion and display allocations without double counting imports

### Requirement: Asynchronous direct scene input
Lab 69 SHALL render Hangar RT and Sponza directly into the two imported UHD FP16 endpoints and overlap the next source submission with real-frame presentation.

#### Scenario: Shared render target
- **WHEN** the driver exposes linear color attachments with zero offset and a 30720-byte row pitch
- **THEN** each render pass writes the alternating endpoint consumed by AGC without an image-to-buffer transfer
- **AND** incompatible layouts fail initialization before frame submission

#### Scenario: Delayed or failed completion
- **WHEN** the next endpoint is in flight
- **THEN** the presenter rejects a second producer submission and keeps the slot unavailable until its fence succeeds
- **AND** an uncertain submission or wait prevents recycling the memory

#### Scenario: Hardware comparison
- **WHEN** a run presents 120 pairs
- **THEN** it reports confirmed flip intervals, observed source completion, residual fence wait and live allocations for comparison to Lab 68

### Requirement: Standalone AGC SDK
The optional GPL C99 SDK SHALL expose a versioned public header and a separately built static library without Vulkan, viewer or VideoOut dependencies.

#### Scenario: External memory and frame ownership
- **WHEN** the caller initializes ABI 1 with a budget and paired allocation callbacks
- **THEN** the runtime validates the budget before allocating, rejects overlapping or incompatible surface ranges and releases each acquired allocation on clean shutdown
- **AND** successful X2 generation retains the newer endpoint for the next pair

#### Scenario: Supported native layouts
- **WHEN** the caller supplies two ready UHD BT.2020 FP16 images with matching linear or uncompressed 64 KiB R_X layout and a retired tiled PQ10 output
- **THEN** the runtime consumes their addresses directly and generates a midpoint without a staging copy

#### Scenario: Matching SDR and HDR profiles
- **WHEN** all three slots match at 1920×1080, 2560×1440 or 3840×2160
- **THEN** the SDK SHALL select a same-size graph for tiled RGBA8 SDR in all slots or matching linear or tiled FP16 HDR inputs with tiled PQ10 output
- **AND** mixed profiles, invalid pitches and undersized surfaces including tile padding are rejected before submission

#### Scenario: Profile switch
- **WHEN** a flexible session clears surfaces and registers a new profile
- **THEN** the SDK retains the enable state, drops prior history and requires two fresh inputs before generating

#### Scenario: Bypass and recovery
- **WHEN** the caller disables generation, requests an unsupported size, loses an input or reports a busy output
- **THEN** the API can bypass generation and the caller presents real frames while rebuilding history
- **AND** uncertain GPU completion prevents reuse and shutdown

#### Scenario: Allocation-free capability query
- **WHEN** a serialized caller queries a resolution, layout pair, primaries, range, transfer functions and flow before initializing AGC
- **THEN** the SDK SHALL return aligned runtime storage by owner and required surface capacities, pitches and alignments without allocating GPU memory
- **AND** Flow 33 supports full-range BT.709 sRGB RGBA8 or linear BT.2020 FP16 to PQ10

#### Scenario: Opt-in Flow 50
- **WHEN** a caller queries and opens a fixed Flow 50 profile
- **THEN** only 1920×1080 full-range BT.709 sRGB tiled RGBA8 SHALL be supported, with 20 MiB of aligned runtime storage
- **AND** history resets and queries of other profiles SHALL preserve the selected flow until shutdown
- **AND** the flexible session SHALL retain Flow 33

#### Scenario: Paired quality and performance
- **WHEN** the 1080p SDR comparison runs on PS5
- **THEN** the client SHALL alternate Flow 33 and 50, measure confirmed display intervals and GPU times, and compare generated RGB to rendered half-step samples outside the timed windows

#### Scenario: Profile-sized session
- **WHEN** a caller opens a fixed profile
- **THEN** the SDK SHALL reject insufficient budgets before allocation and restrict registration to the queried profile
- **AND** steady-state generation SHALL require no additional allocations

#### Scenario: Independent measurement
- **WHEN** a pair completes
- **THEN** the SDK SHALL report the newer sequence, allocation and bypass counts and available GPU times for seed, real and added work
- **AND** the cooperating 1080p SDR renderer SHALL count confirmed flips separately and preserve the input mappings on uncertain completion

#### Scenario: Optimized 1080p SDR graph
- **WHEN** a caller selects 1920×1080 SDR at Flow 33
- **THEN** the fixed session SHALL report 14 MiB of aligned runtime mappings and preserve Flow 33 and phase 0.5 throughout generation
- **AND** the comparison client SHALL check full tiled midpoint fingerprints against the reference outside timed presentation

#### Scenario: Independent clients
- **WHEN** Hangar RT and Sponza use the public API in a sustained run
- **THEN** they check resource accounting, reset history between windows and report sampled output signatures, confirmed flips and release status

#### Scenario: Tiled Flow 33 matrix
- **WHEN** the lab opens fixed SDR and HDR sessions at 1080p, 1440p and 2160p
- **THEN** SDK GPU mappings SHALL total 14, 18 and 32 MiB respectively
- **AND** the lab SHALL report generation spans separately from confirmed flip intervals and check neutral output levels

#### Scenario: 1080p SDR scene comparison
- **WHEN** the renderer replays the same camera path at Flow 33 and Flow 50
- **THEN** the lab SHALL measure confirmed cadence and compare sampled generated pixels with separately rendered half steps outside the timed window

#### Scenario: Hangar motion control
- **WHEN** the separate comparison run replays the camera without interpolation
- **THEN** the integer-tick samples must match the original real frames
- **AND** half-step samples report differences against a reference advancing both the camera and baked scene transforms
