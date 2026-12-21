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
