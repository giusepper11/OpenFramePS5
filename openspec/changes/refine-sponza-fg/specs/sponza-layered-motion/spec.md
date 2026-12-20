## Purpose
Exercise foreground visibility and presentation timing in the Sponza viewer on PS5.

## ADDED Requirements

### Requirement: Layered foreground benchmark
The viewer SHALL render moving perforated and alpha-blended geometry and capture matched midpoint references with and without disocclusion correction.

#### Scenario: Foreground crosses a textured background
- **WHEN** six camera paths run in capture mode
- **THEN** the viewer saves 4K endpoints, corrected and untreated midpoints and native references separately from the timing run

### Requirement: Bounded late sampling
The viewer SHALL preserve real and generated ordering while delaying sampling within a bounded deadline.

#### Scenario: Timed run
- **WHEN** FG runs after a reset
- **THEN** the first frame is real and subsequent confirmed midpoints and real flips retain their sample timestamps for latency analysis
