// Independent host control for the native optical flow probe.
import assert from 'node:assert/strict';
import { backend, image } from '../fsr31/backend.mjs';
import { opticalFlow } from '../fsr31/sequence.mjs';

import { writeFileSync } from 'node:fs';
const [modules, runner, destination] = process.argv.slice(2);
const dispatch = backend(modules, runner);
const d = 128, history = {};
const records = [];
for (let frame = 0; frame < 12; ++frame) {
    const color = image(d, d, 'rgba32f');
    for (let y = 0; y < d; ++y) for (let x = 0; x < d; ++x) {
        const u = (x + d - (frame === 6 || frame === 11 ? 4 : 0)) % d;
        const luma = ((u*37 + y*19 + u*y*3) % 96 + (frame >= 7 ? 144 : 8)) / 256;
        for (let i = 0; i < 4; ++i)
            color.buffer.writeFloatLE(i === 3 ? 1 : luma, (y*d+x)*16+i*4);
    }
    let passes = 0;
    const flow = opticalFlow((name, groups, inputs) => {
        ++passes;
        return dispatch('ffx_' + name + '.base.spv', groups, inputs);
    }, d, frame, color, history);
    const scd = history.scd.buffer;
    const score = scd.readFloatLE(), bits = scd.readUInt32LE(4);
    records.push(flow.buffer, scd);
    let moving = 0, left = 0;
    for (let i = 0; i < flow.buffer.length; i += 8) {
        const x = flow.buffer.readInt32LE(i), y = flow.buffer.readInt32LE(i+4);
        if (x || y) ++moving;
        if (x === -4 && y === 0) ++left;
    }
    console.log(frame, 'passes', passes, 'score', score, 'history', bits, 'moving', moving, 'left', left);
    assert.equal(passes, 24);
    assert.equal(scd.readUInt32LE(8), 0);
    assert.equal(bits & 1, Number(score > Math.fround(0.45)));
    if (frame > 0) assert.equal(bits & 1, Number(frame === 7));
    if (frame <= 5 || (bits & 15)) assert.equal(moving, 0);
    else assert(left > 128, 'expected a majority of (-4, 0) vectors on a 32/64-lane GPU');
}
if (destination) writeFileSync(destination, Buffer.concat(records), {flag:'wx'});
