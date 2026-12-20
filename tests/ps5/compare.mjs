import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { backend } from '../fsr31/backend.mjs';
import { sequence } from '../fsr31/sequence.mjs';

const [modules, runner, probe, capture] = process.argv.slice(2);
const child = spawnSync(probe, [capture], { encoding: 'utf8' });
if (child.error) throw child.error;
const log = child.stdout + child.stderr;
assert.equal(child.status, 0, log);
assert.doesNotMatch(log, /Validation Error|VUID-/);
const actual = readFileSync(capture);
const dispatch = backend(modules, runner);
let offset = 0;
for (const mode of ['aa', 'upscale']) {
    let frames = 0;
    sequence(mode, (record, inputs) => {
        const outputs = dispatch(record.file, record.groups, inputs);
        if (outputs.rw_upscaled_output) {
            const reference = outputs.rw_upscaled_output.buffer;
            let peak = 0;
            for (let i = 0; i < reference.length; i += 4) {
                const delta = Math.abs(actual.readFloatLE(offset+i) - reference.readFloatLE(i));
                assert(delta <= 1e-5, mode + ' frame ' + record.id + ' byte ' + i + ' delta ' + delta);
                peak = Math.max(peak, delta);
            }
            offset += reference.length;
            ++frames;
            console.log(mode, record.id, 'max absolute error', peak);
        }
        return outputs;
    }, true);
    assert.equal(frames, 4);
}
assert.equal(offset, actual.length);
