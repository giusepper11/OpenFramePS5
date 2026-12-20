import assert from 'node:assert/strict';
import {sample} from './monitor_memory.mjs';

const base='ps5_direct_memory_bytes 1024\nps5_direct_memory_largest_free_bytes 0\n';
assert.equal(sample('').blockStatus,'missing');
assert.equal(sample(base).blockStatus,'observed');
assert.equal(sample(base).largestFreeBytes,0);
assert.equal(sample(base.replace('1024','0')).blockStatus,'invalid-pool');
assert.equal(sample(base+'ps5_exporter_collector_success{collector="direct_memory"} 0').blockStatus,'failed');
const s=sample('ps5_game_running 1\nps5_game_info{title_id="TEST"} 1\nps5_process_resident_bytes{name="eboot.bin"} 1e6');
assert.equal(s.residentBytesByName['eboot.bin'],1000000);
assert.equal(s.titleId,'TEST');
assert.equal(s.blockStatus,'missing');
console.log('Synthetic memory telemetry checks passed');
