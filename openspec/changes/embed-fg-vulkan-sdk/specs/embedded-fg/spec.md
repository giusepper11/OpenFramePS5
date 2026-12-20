# Embedded frame generation

## Purpose

Allow Vulkan renderers to use Compact while retaining control of GPU scheduling and presentation.

## ADDED Requirements

### Requirement: External recording

The optional SDK SHALL record Compact processing into a caller-owned Vulkan command buffer using borrowed inputs and a caller-owned output texture at the processing resolution. The initial profile SHALL support 1920×1080.

#### Scenario: Consecutive frames
- **WHEN** a renderer supplies consecutive valid endpoints and completes the recorded GPU work
- **THEN** it can consume the generated midpoint on the GPU without importing display slots, submitting through the SDK, waiting for queue idle or reading back to the CPU

#### Scenario: Borrowed inputs
- **WHEN** the renderer supplies compatible current depth, prior depth and motion views at 1280×720 or 1920×1080
- **THEN** the SDK records no image copies, writes directly to the supplied midpoint and leaves the borrowed views alive

#### Scenario: Outstanding work
- **WHEN** a caller records another endpoint before completing the previous recording
- **THEN** the request fails without changing the pending history and completion is accepted exactly once

#### Scenario: First frame or scene change
- **WHEN** the renderer starts a sequence or resets the history
- **THEN** the SDK reports no valid midpoint and the renderer can present its real frame

#### Scenario: Invalid request
- **WHEN** a required resource handle is absent
- **THEN** the SDK rejects the request without advancing the temporal history

### Requirement: Resource lifetime and accounting

The SDK SHALL specify external synchronization obligations and provide a query for the embedded memory budget before processing begins.

#### Scenario: Resource planning
- **WHEN** a renderer queries the supported profile
- **THEN** it can distinguish the SDK allocation budget from the cost of borrowed images and driver resources

#### Scenario: Custom allocator
- **WHEN** the client supplies an allocator with aligned nonzero offsets
- **THEN** the SDK honors offsets, rejects budgets below the required bytes and releases all successful allocations on failure or teardown

#### Scenario: Retirement
- **WHEN** the renderer completes outstanding work and releases the context
- **THEN** the renderer retains ownership of its device, command buffers and images

### Requirement: Independent distribution

The optional SDK SHALL provide public C headers, a PS5 archive and a reference consumer independent of the sample viewers.

#### Scenario: External consumer
- **WHEN** a C99 renderer uses the matching target archive, installed headers and documented dependencies
- **THEN** it can link the recording interface without viewer sources or private SDK headers

#### Scenario: Existing applications
- **WHEN** a client retains the existing Compact display API or uses the portable CPU package
- **THEN** it can continue using its existing interface without adopting the recording API
