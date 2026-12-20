# Spec Delta

## ADDED Requirements

### Requirement: Reject unsupported border confidence

The candidate SHALL prevent a weak or ambiguous coarse match from
becoming a trusted local shift on insufficient common support. Changed
pixels without a trusted local estimate SHALL use the existing reliable
global recovery or repeat A when no usable estimate exists.

#### Scenario: False strong corners

- **WHEN** subpixel target 1 is reconstructed
- **THEN** neither lower corner block trusts the spurious (−12,8) local shift and full-frame RGB SAE is at most 384
- **AND** neither lower 8×8 corner has higher SAE than half search on that target

#### Scenario: Transparent overlay

- **WHEN** transparency target 1 is reconstructed
- **THEN** full-frame SAE is at most 26,128 and neither lower 8×8 corner exceeds its corresponding half-search SAE

#### Scenario: Insufficient evidence

- **WHEN** a changed pixel has no supported local or global estimate
- **THEN** its output equals unwarped A and it contributes to the fallback count

### Requirement: Preserve supported motion at occlusions

The candidate SHALL allow a strong coarse estimate to remain usable when
a unique refinement confirms its displacement on sufficient support but
weakens its confidence. Tied, unsupported or conflicting refinement SHALL
NOT inherit strong confidence solely from the coarse estimate.

#### Scenario: Mixed foreground and background

- **WHEN** occluder target 3 is evaluated on the original endpoints
- **THEN** the two blocks starting at (16,16) and (16,24) retain usable (+4,0) motion
- **AND** the 64 B-only pixels have total RGB SAE at most 5,192 and the full frame has SAE at most 48,858

#### Scenario: Disagreement or ambiguity

- **WHEN** the coarse estimate is strong but refinement ties, has no common support or selects another shift
- **THEN** no coarse confidence inheritance is recorded and any refined displacement must qualify independently

### Requirement: Audit the candidate against frozen controls

The opt-in host comparison SHALL report deterministic synthetic scores,
confidence decisions and global rescues for half, original hierarchical
and corrected hierarchical predictions on identical inputs. The original
three-method CSV and panels SHALL remain unchanged. Only the scorer may
use references, masks or scene identity.

#### Scenario: Complete paired run

- **WHEN** the comparison runs with and without visual export
- **THEN** both reports match with 150 predictions, 363 scored rows and one unscored cut reset
- **AND** export produces 50 lossless panels with reference, predictions and absolute errors, excluding the cut

#### Scenario: Protected regions and exact controls

- **WHEN** the candidate is assessed for advancement
- **THEN** advancement requires exact static pixels, exact even translation interiors, lower pooled full-frame SAE than half and no increase over half for any individual reticle, ring, A-only or B-only strip
- **AND** a regression in one protected region blocks advancement even if pooled error falls

#### Scenario: Invalid pair

- **WHEN** an unsupported extent or timing without a valid midpoint is supplied
- **THEN** estimation fails without altering predictions or diagnostics

#### Scenario: Export failure

- **WHEN** a valid comparison requests an unwritable export destination
- **THEN** the runner exits nonzero with a diagnostic
