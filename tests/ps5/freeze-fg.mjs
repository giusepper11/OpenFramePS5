// Independent reference. Run twice on the same 32/64-lane device.
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { backend } from '../fsr31/backend.mjs';
import { sequence } from '../fsr31/sequence.mjs';

const [modules, runner, control, destination] = process.argv.slice(2);
const dispatch = backend(modules, runner);
const inventory = JSON.parse(readFileSync(join(modules, 'modules.json'))).modules;
const flow = readFileSync(control);
assert.equal(flow.length, 12*(2048+12));
const chunks = [flow];
let count = 0;
for (const [mode, name] of ['external','combined'].entries()) {
    let pass = 0;
    sequence(name, (record, inputs) => {
        const result = dispatch(record.file, record.groups, inputs);
        if (!record.file.startsWith('ffx_frameinterpolation')) return result;
        if (record.file.includes('reconstruct_and_dilate')) pass = 0;
        const add = (binding, r, kind) => {
            const { width = 16, height = 1, buffer } = r;
            const channels = buffer.length/(4*width*height);
            assert([1,2,4].includes(channels));
            if (kind === 1 || kind === 2) for (let i = 0; i < buffer.length; i += 4) {
                if (kind === 2 && i%16 === 12) continue;
                assert(Number.isFinite(buffer.readFloatLE(i)));
            }
            chunks.push(Buffer.from(new Uint32Array([mode,record.id,+record.reset,pass,binding,
                width,height,channels,kind]).buffer), buffer);
            ++count;
        };
        if (pass === 1) {
            add(0, inputs.r_optical_flow, 3);
            add(1, inputs.r_optical_flow_scd, 4);
        }
        const r = inventory.find(m => m.file === record.file).reflection;
        for (const b of [...(r.images ?? []), ...(r.ssbos ?? [])].sort((a,b) => a.binding-b.binding)) {
            const output = result[b.name];
            add(b.binding, output, b.name === 'rw_output' ? 2 : output.format?.endsWith('f') ? 1 : 0);
        }
        ++pass;
        return result;
    }, true);
}
const data = Buffer.concat(chunks);
writeFileSync(destination, data, {flag:'wx'});
console.log(count, data.length, createHash('sha256').update(data).digest('hex'));
