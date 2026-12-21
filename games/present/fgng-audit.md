# FGNG compatibility audit, 2026-12-21

## Scope and evidence

The [1.0.0 release](https://github.com/Swordpdf/ps5-fgng/releases/tag/v1.0.0)
documents 01.002.001 and a separate LSFG 4.0 variant for 4K output.
The [LSFG branch](https://github.com/Swordpdf/ps5-fgng/tree/818e3108fc49ed38324f4fdb3623a7db08ff30a0)
is distinct from the base of both proposals. The reports below are from
the PR authors. Neither identifies LSFG as the generator tested.

| Proposal | Head | Test evidence |
|---|---|---|
| [279](https://github.com/Swordpdf/ps5-fgng/pull/279) | de061fd416ad75496037cbb028b05b7b8ec564c8 | PPSA01547 01.003.001, Pro 13.00, 120 Hz HDR. Reports 30 to 60 and 40 to 120. Reused prebuilt release components. A full build was requested. |
| [281](https://github.com/Swordpdf/ps5-fgng/pull/281) | cad95ecb113215ffa2b85a3c89c3f9831b345535 | Pro 13.00, reported 29.8 to 59.7 for PPSA01547 01.003.001 and PPSA38500 01.002.001. PPSA38500 01.003.001 only had offline evidence. |

Both were open against main at d0417f5a06980b3cebbaa4f03237d4f064930f72.
The [comparison](https://github.com/Swordpdf/ps5-fgng/compare/de061fd416ad75496037cbb028b05b7b8ec564c8...cad95ecb113215ffa2b85a3c89c3f9831b345535)
placed 281 three commits ahead with zero behind. These are stacked changes,
not independent confirmations. Neither file list contains an LSFG graph
update. This does not establish binary compatibility with the LSFG branch.

## OpenFrame integration

The offline checker keys evidence by exact title and version. It calls
the existing [NGP inventory](ngp_inventory.py) in memory. The verified
local graph has 256 images, 32 shaders, four lists, 666 dispatch records
and 4,818 bindings. The [cooperative executor](lsfg4.md) scales linear
1080p SDR surfaces through the internal 4K flow-50 graph. This check does
not establish an input surface or a matching output path in a commercial
game. No FGNG loader, game modification or shader binary is included.

Run from this directory using Python 3.

```sh
python3 -B test_fgng_check.py
python3 -B fgng_check.py "$OF_NGP_KIT" session.json
```

Supply a JSON object with title_id, version, firmware and samples. Collect
the first three from Manager metadata. Each sample is one flattened
build 13 status snapshot from the same application session. Duplicate
windows are counted once. The checker rejects mismatched title IDs,
unknown title/version pairs and inconsistent snapshots. A high display
rate alone never qualifies for L1.

## Hardware observation

PS5 Slim firmware 13.60, PPSA01547 01.003.001, OpenFrame monitor build 13.
The post-startup interval yielded 54 unique valid windows, median 29.970
display flips/s and zero reported skips within those windows. An earlier
startup snapshot was invalid and excluded from this interval. No gameplay
scene was verified. The monitor reported L0, no final surface and frame
generation off. Neither PR was run on the console. The game and monitor
exited. This was a telemetry test only.

L1 would require a cooperating producer of synchronized final surfaces,
execution of the identified LSFG graph and confirmation that its generated
frames reached the display. None was demonstrated in this GTA VI run.

## Follow-up check of the two source trees

At the revisions above, only the LSFG branch contained all four of
`common/ng_pack.h`, `gpu/ng_graph.c`, `tools/ngpack.py` and `docs/LSFG4.md`.
None of these paths was present in the #281 tree. No merged game build
was installed or tested. The cooperative adapter now delays history
commit until its submission fence completes.

A separate unmodified-title baseline using monitor build 13 recorded
92 valid post-startup windows (45.979 s of summed display intervals).
The median was 29.970 and the highest window was 29.971 flips/s.
Zero windows fell within 59–61 flips/s. No observed counter gaps occurred
inside those windows. This does not measure the performance of FGNG or
LSFG on the title. The scene was not observed.
