# Spec Delta

## ADDED Requirements

### Requirement: Run offscreen Vulkan parity checks

The host laboratory SHALL expose a separate, opt-in Vulkan parity test. Its
default build and installed SDK SHALL remain usable without Vulkan. An
enabled run SHALL identify the Vulkan device and report the synthetic cases
and comparison counts. Failure to obtain a usable device or complete Vulkan
execution SHALL fail the test with a diagnostic.

#### Scenario: Protocol 5 endpoints

- **WHEN** the test runs with a usable Vulkan device
- **THEN** it dispatches each kernel on the 50 eligible synthetic 64×48 endpoint pairs from protocol 5 and reports whether each result matches its CPU reference byte for byte
- **AND** it omits the pair across the marked scene cut

#### Scenario: Device execution is unavailable

- **WHEN** the Vulkan test is enabled and no compatible compute device is available
- **THEN** the test fails with a device diagnostic and reports no parity result

#### Scenario: A result diverges

- **WHEN** a kernel result differs from the CPU expectation
- **THEN** the test fails and identifies the first kernel, case, pixel coordinate and differing channel, footprint mask or padding word with expected and actual values

### Requirement: Match packed RGB8 copy and blend

The copy kernel SHALL reproduce the previous endpoint. The blend kernel
SHALL average corresponding RGB channels independently and round down.
Both SHALL clear the upper byte of each active packed RGB8 result word.

#### Scenario: Odd per-channel sum

- **WHEN** the previous pixel is (0, 255, 17) and the current pixel is (255, 254, 22)
- **THEN** copy returns (0, 255, 17) and blend returns (127, 254, 19)

### Requirement: Match half-pixel reconstruction with supplied displacement

The reconstruction test SHALL accept a supplied signed displacement D in
half-pixel sampling coordinates. At position p it SHALL sample A and B at
2p−D and 2p+D respectively, use the CPU reference rounding, and report
which footprints are complete. It SHALL average two valid samples rounded
down, use the single valid sample when available, and copy unwarped A
when neither is valid.

#### Scenario: Integer and fractional footprints

- **WHEN** the test exercises zero displacement and signed odd displacements with integer, one-axis fractional and two-axis fractional samples
- **THEN** each valid channel is computed as `floor((sum of four taps + 2) / 4)`, with taps duplicated on integer axes
- **AND** reversing the endpoints and negating the displacement preserves results where both footprints are valid and exchanges the footprint bits where only one is valid

#### Scenario: Border support

- **WHEN** a footprint reaches the last integer texel or extends half a pixel outside the image
- **THEN** the integer footprint is valid and the out-of-bounds footprint is invalid
- **AND** the result and the footprint mask agree with the CPU expectation at edges and corners, including where neither footprint is complete

### Requirement: Preserve padding and reject invalid layouts

The parity test SHALL compare active pixels and verify that the dispatch
leaves row padding and trailing guards intact. It SHALL reject invalid
extents, strides or backing ranges before dispatch.

#### Scenario: Padded dimensions and partial workgroups

- **WHEN** all three kernels run on the synthetic 127×73 control with distinct padded strides for the two inputs and output
- **THEN** every active output matches its CPU expectation and every padding and guard word retains its sentinel value

#### Scenario: Short stride or buffer

- **WHEN** the proposed row stride is shorter than the active row or the supplied buffer range is too small
- **THEN** the test harness rejects the dispatch and the output sentinel remains intact
