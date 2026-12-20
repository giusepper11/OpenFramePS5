# External PS5 observations

## Optional direct memory observer

Use the homebrew SDK compiler on PATH. Test the range checks on the host
and the TSV parser with synthetic data before a separately authorized run.

```sh
cc -std=c99 -DTEST_OBSERVER tests/ps5/direct_observer.c -o build/test-observer
build/test-observer
node tests/ps5/test_direct.mjs
prospero-clang -O2 tests/ps5/direct_observer.c -o build/OpenFrame-Budget.elf
node tests/ps5/summarize_direct.mjs build/observer.tsv
```

The independent observer writes a fresh /data/OpenFrame-budget-EPOCH.tsv
for 5400 iterations about one second apart. Copy to the host as observer.tsv.
Each triplet queries the same pool with alignment arguments 0, 16384 and
65536 bytes. No direct memory is allocated to test availability. The
observer itself has process overhead. Negative output sizes are sentinels.
Keep return codes and failed observations. Only complete triplets contribute
to the summary. Compare epoch times with the host trace after checking clock
offsets. A successful result concerns the observer's range only. Never add
the three results or treat them as a game's safe incremental allocation.

## Exporter trace

Use a trusted LAN and a separately authorized [ps5-exporter](https://github.com/Marice/ps5-exporter) instance. Use Node 22 or newer. Keep traces private under an existing ignored build directory. The recorder issues GET requests to the metrics endpoint only. It never starts a service or launches a title.

```sh
node tests/ps5/test_monitor_memory.mjs
node tests/ps5/monitor_memory.mjs "$CONSOLE_IPV4" build/menu-and-game.jsonl 3600
node tests/ps5/summarize_memory.mjs build/menu-and-game.jsonl
```

Run the summary in a separate shell while capturing. Use a fresh filename on every run. Create an adjacent file with the additional suffix `.stop` to end early. Confirm new menu observations on disk and check collector status before manual launch. Record UTC notes for loading, gameplay, travel and exit. A title ID alone cannot distinguish these phases.

Samples target one second without overlapping requests. Duration includes network time. Review actual intervals and missing measurements. The external largest free range is distinct from total free memory, pool size, and memory available in a title. A valid reported zero remains zero. The exporter can report a pool without a free range. Per-name resident bytes aggregate processes. Wired bytes and residency must not be added to the pool. Flexible memory and game allocator headroom remain unknown. No safe game budget follows from this trace alone.
