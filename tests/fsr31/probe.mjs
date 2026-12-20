import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { backend, image, validate } from './backend.mjs';

const [directory, executable] = process.argv.slice(2);
const run = backend(directory, executable);
const file = 'ffx_opticalflow_prepare_luma_pass.base.spv';
const module = JSON.parse(readFileSync(join(directory, 'modules.json'))).modules.find(m => m.file === file);
const code = readFileSync(join(directory, file));
assert.throws(() => validate(module, code.subarray(4)), /hash mismatch/);
module.reflection.images[0].binding++;
assert.throws(() => validate(module, code), /binding mismatch/);

const color = new Float32Array(32 * 32 * 4);
for (let i = 0; i < 1024; ++i) color[i*4 + i%4] = 1;
const constants = Buffer.alloc(32);
constants.writeUInt32LE(32);
constants.writeUInt32LE(32, 4);
const inputs = {
    r_input_color: image(32, 32, 'rgba32f', color),
    rw_optical_flow_input: image(32, 32, 'r32ui'),
    'type.cbOF': { buffer: constants }
};
assert.throws(() => run(file, [1, 1, 1], { ...inputs, rw_optical_flow_input: image(32, 32, 'r32f') }),
              /incompatible format/);
const result = run(file, [1, 1, 1], inputs).rw_optical_flow_input.buffer;
for (let i = 0; i < 1024; ++i) assert.equal(result.readUInt32LE(i*4), [54, 182, 18, 0][i%4]);
console.log('AMD optical flow luma: 1024 exact synthetic pixels. Negative controls passed.');
