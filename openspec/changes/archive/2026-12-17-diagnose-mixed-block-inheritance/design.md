# Design

## Context

The scaled CPU lab already holds four predictions, a midpoint layer mask and block evidence. Its crop ranking uses corrected minus original background SAE. See proposal.md for the open question.

## Goals / Non-Goals

Measure where inheritance changes sampling and error on fixed synthetic inputs. Keep half search as baseline and preserve all existing reports. Policy tuning, coarse global scoring, Vulkan synthesis and console measurements remain out of scope.

## Decisions

- Add `--diagnose-inheritance` to the scaled runner, compatible with `--crops` and `--720p`. Reuse the existing 64×48 control in the routine run. A separate estimator would risk diverging from the measured policy.
- Classify clipped output blocks after prediction from active midpoint mask pixels. A coarse footprint can cross a boundary even for a pure output block, so retain pure groups and report coarse and refined vectors alongside support and action. Never feed the classification back into search.
- Group by corrected inheritance status within each class. Count each pixel once using the existing stationary, fallback, local and global routing rules for both predictions. Accumulate signed 64-bit RGB SAE differences per pixel into negative, zero and positive bins with counts. Keep both absolute totals to check against direct image scoring.
- Retain the original crop ranking and tie order. Join block traces to the six existing crops by case and coordinates. Use veto-only for attribution because comparing against original can also include veto effects. Report all target totals in stable order even when a crop shows only one failure.

## Risks / Trade-offs

- A net gain can hide background damage. Check each layer and direction of change separately.
- Mirroring and partial tiles can change block membership. Recompute masks in output coordinates and test clipped edges.
- Synthetic correlations may depend on texture or alignment. Document exceptions and leave the policy decision open.

## Migration Plan

The flag is opt-in. Omitting it restores the existing output without any SDK or data migration.
