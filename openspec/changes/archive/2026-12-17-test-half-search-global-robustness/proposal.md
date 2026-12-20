# Proposal

## Why

Half Search produced equal pixel errors at both global scoring resolutions on the scaled fixtures, whose endpoint displacements are even. Reduced global scoring can only return even output shifts, and averaging can erase texture detail needed to distinguish candidates.

## What Changes

- Add an opt-in synthetic comparison holding Half Search local motion fixed while changing global scoring resolution.
- Exercise signed odd translations, exposure changes and fine textures at different sampling phases alongside matched controls.
- Report when global estimates differ, which pixels use them and how much error changes at borders and in the interior. Record the evidence for advancing or holding reduced global scoring.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interpolation-evaluation` gains paired stress cases for Half Search global recovery.

## Impact

The work affects the scaled CPU lab, C tests, CTest and experiment documentation. It preserves existing outputs, the installed SDK, the workload model and pending Vulkan work.
