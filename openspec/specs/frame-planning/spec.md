# Frame Planning Specification

## Purpose

Select a candidate input path and source timestamp for a pair of real frames.
The planner borrows resource handles for one call and performs no GPU work.

## Requirements

### Requirement: Validate frame descriptors before planning

The planner SHALL require a current frame, an output pointer and valid input
descriptors. Each supplied frame SHALL have the supported API version, a
color handle and nonzero dimensions. Errors SHALL leave the output unchanged.

#### Scenario: Invalid previous frame during resize

- **WHEN** a previous frame has zero width and the current frame is valid
- **THEN** the planner returns `OF_INVALID_ARGUMENT` without writing the output

#### Scenario: Unknown API version

- **WHEN** a supplied frame uses an unsupported API version
- **THEN** the planner returns `OF_UNSUPPORTED_VERSION` without writing the output

### Requirement: Choose a representable source time

The planner SHALL return the current real frame on startup, explicit reset or
resize. For a same-size pair it SHALL reject non-increasing timestamps and
choose the midpoint rounded down to whole microseconds when one exists.

#### Scenario: Synthetic 30 FPS pair

- **WHEN** two same-size frames have timestamps 1000000 and 1033333 microseconds
- **THEN** the candidate timestamp is 1016666 microseconds

#### Scenario: Reset after a cut

- **WHEN** the caller supplies no previous frame
- **THEN** the plan is `OF_PRESENT_REAL` at the current timestamp

#### Scenario: Resize with a restarted clock

- **WHEN** dimensions change and the current timestamp precedes the previous one
- **THEN** the plan is `OF_PRESENT_REAL` at the current timestamp

#### Scenario: No integer midpoint

- **WHEN** two same-size frames are one microsecond apart
- **THEN** the plan is `OF_PRESENT_REAL` at the current timestamp

### Requirement: Select shared input resources

For an intermediate candidate the planner SHALL select the richest supported
path shared by both frames. Motion vectors alone SHALL NOT promote the path.

#### Scenario: Only one depth resource

- **WHEN** both frames have color and motion vectors but only one has depth
- **THEN** the path is `OF_COLOR_ONLY`

#### Scenario: Missing motion vectors on one frame

- **WHEN** both frames have depth but only one has motion vectors
- **THEN** the path is `OF_COLOR_DEPTH`

#### Scenario: All resources available

- **WHEN** both frames have color, depth and motion vectors
- **THEN** the path is `OF_COLOR_DEPTH_MOTION`
