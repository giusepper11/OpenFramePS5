## MODIFIED Requirements

### Requirement: Withhold intermediate images

The laboratory SHALL generate seven 64×48 RGB8 frames per scene at nominal
60 Hz, indexed 0 through 6. Each method SHALL receive only successive even
endpoints, their dimensions and timing. Only the protocol 5 hybrid may retain
motion evidence from the preceding pair. The scorer SHALL compare predictions
directly with the intervening odd frame by index without spatial alignment.
Reference pixels, masks, scene motion and prior predictions SHALL remain
unavailable to the methods.

#### Scenario: A complete uninterrupted sequence

- **WHEN** a scene has no reset between endpoints
- **THEN** pairs (0,2), (2,4) and (4,6) are scored against 1, 3 and 5 respectively

#### Scenario: Microsecond rounding

- **WHEN** endpoints 2 and 4 have timestamps 33333 and 66666 microseconds
- **THEN** the source candidate at 49999 microseconds is scored against index 3 at 50000 microseconds

#### Scenario: Withheld answer changes

- **WHEN** only the withheld image changes from an exact match to a different image
- **THEN** the predictions remain identical and the measured error changes

## ADDED Requirements

### Requirement: Compare hybrid reconstruction on matched inputs

Protocol 5 SHALL run the six existing methods and hybrid on the 47 protocol
4 pairs plus three cue-loss pairs. It SHALL preserve earlier protocols,
common image bytes and scores, and keep protocol 1 as the default.

#### Scenario: Complete report

- **WHEN** the lab runs with `--protocol 5`
- **THEN** it emits 350 predictions, 847 scored rows and one unscored cut reset
- **AND** identical CSV with and without export and 1200 images with export

#### Scenario: Invalid invocation

- **WHEN** the protocol option is invalid or an export fails
- **THEN** the command fails with a diagnostic

### Requirement: Recover uncertain pixels and revalidate occlusions

Hybrid SHALL use global and local confidence, compensate additive brightness
changes and distinguish bilateral and unilateral bilinear sampling. It SHALL
recheck one-sided decisions for conflicting motion evidence and retain the
existing choice where revalidation is inconclusive.

#### Scenario: Fractional border

- **WHEN** hybrid processes a clean subpixel pair
- **THEN** 2760 bilateral pixels and 308 pixels with one valid footprint are exact and four unsupported pixels retain fallback

#### Scenario: Brightness ramp

- **WHEN** the lighting sequence is scored
- **THEN** hybrid reduces full-frame absolute error relative to both robust and global motion

#### Scenario: Crossing objects

- **WHEN** crossing and occluder are scored
- **THEN** revalidation reduces crossing absolute error relative to robust and occluder remains exact

#### Scenario: Invalid pair

- **WHEN** dimensions or timestamps are invalid
- **THEN** the call fails without modifying prediction, diagnostics or history

### Requirement: Limit temporal evidence

Hybrid SHALL use a reliable preceding displacement only to resolve compatible
ties on a contiguous pair. It SHALL discard evidence across scene changes,
cuts and timing gaps and never propagate a tie as new evidence.

#### Scenario: Missing cue

- **WHEN** a moving cue leaves the search area and the prior motion ties for best
- **THEN** the next ambiguous midpoint uses history and improves over a cold start
- **AND** another ambiguous pair cannot reuse that evidence

#### Scenario: Unobservable motion

- **WHEN** all repeated endpoints are identical without a prior cue
- **THEN** no pixel uses history and all errors remain in the scores

### Requirement: Audit hybrid choices

Protocol 5 SHALL report disjoint counts for sampling decisions, local
confidence and recovery sources on hybrid full rows and export their maps.

#### Scenario: Inspect diagnostics

- **WHEN** the three hybrid maps are decoded for each scored pair
- **THEN** each reproduces its own counts totaling 3072 pixels including border, revalidation and history choices in the source map
