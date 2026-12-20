# Spec Delta

## ADDED Requirements

### Requirement: Compare the cost of local evidence and global resolution

The host estimator SHALL offer a separate deterministic synthetic comparison for half, original, corrected, veto-only and the three restricted inheritance policies at both global scales. Each row SHALL identify local and global extents, block candidates, independent rankings, global pixel comparisons, logical reads and writes, and peak live bytes under stated lifetime assumptions.

#### Scenario: Global scoring only
- **WHEN** global scoring for 1280×720 output changes from full to reduced
- **THEN** comparisons change from 289 × 1272 × 712 to 289 × 632 × 352 with identical local candidate counts
- **AND** storage and traffic account for each shared allocation once and identify any extra live buffers

#### Scenario: Independent evidence
- **WHEN** the policy requires a strong independent winner
- **THEN** the estimate distinguishes additional quadrant ranking and storage from shared sample comparisons and states the assumed reuse
- **AND** a support-only restriction does not require independent candidate rankings

#### Scenario: Portable estimates
- **WHEN** the optional comparison runs twice without a GPU
- **THEN** both reports match at 720p, 1080p and 2160p and distinguish estimates from hardware measurements
- **AND** default invocation retains its nine existing rows

#### Scenario: Invalid workload
- **WHEN** dimensions, stride, slot count, global scale or arithmetic exceed the supported domain
- **THEN** the estimator rejects the request with a diagnostic and no valid estimate for that input
