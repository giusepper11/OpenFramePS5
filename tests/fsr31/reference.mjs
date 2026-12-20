import assert from 'node:assert/strict';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { backend } from './backend.mjs';
import { sequence } from './sequence.mjs';

const [directory, executable, out, ...selection] = process.argv.slice(2);
const modes = selection.length ? selection : ['aa', 'upscale', 'external', 'combined'];
const dispatch = backend(directory, executable);
const trace = [];
mkdirSync(out, { recursive: true });

// All integer words and all spatial samples participate. The FI shader
// uses RGB and keeps the inpainting mask in its own resource.
function policy(file, name, format) {
    const rgbOnly = name === 'rw_output' && file.includes('frameinterpolation');
    const tolerance = format?.endsWith('f') ? (file.includes('opticalflow') ? 1e-6 : 1e-5) : 0;
    return { rgbOnly, tolerance };
}

function compare(meta, expected, actual) {
    const label = meta.file + ' frame ' + meta.id + ' ' + meta.name;
    assert.equal(actual.length, expected.length, label);
    for (let i = 0; i < expected.length; i += 4) {
        if (meta.rgbOnly && i % 16 === 12) continue;
        if (meta.tolerance) {
            const delta = Math.abs(expected.readFloatLE(i) - actual.readFloatLE(i));
            assert(delta <= meta.tolerance, label + ' float mismatch at byte ' + i + ' delta ' + delta);
        } else {
            assert.equal(actual.readUInt32LE(i), expected.readUInt32LE(i), label + ' at byte ' + i);
        }
    }
}

function replay(capture) {
    let index = 0;
    for (const mode of modes) {
        assert(['aa', 'upscale', 'external', 'combined'].includes(mode));
        sequence(mode, (identity, inputs) => {
            const outputs = dispatch(identity.file, identity.groups, inputs);
            for (const [name, value] of Object.entries(outputs)) {
                const { buffer, width, height, format } = value;
                const meta = { ...identity, name, width, height, format, ...policy(identity.file, name, format) };
                const path = join(out, index + '.bin');
                if (capture) {
                    compare(meta, buffer, buffer);
                    trace.push(meta);
                    writeFileSync(path, buffer);
                } else {
                    assert.deepEqual(meta, trace[index], identity.file);
                    compare(meta, readFileSync(path), buffer);
                }
                ++index;
            }
            return outputs;
        });
        console.log(mode, capture ? 'captured' : 'matched', index, 'cumulative pass outputs');
    }
    assert.equal(index, trace.length);
}

replay(true);
writeFileSync(join(out, 'trace.json'), JSON.stringify(trace, null, 2) + '\n');
replay(false);
const index = trace.findIndex(x => x.tolerance && !x.rgbOnly);
assert(index >= 0);
const original = readFileSync(join(out, index + '.bin'));
const bad = Buffer.from(original);
bad.writeFloatLE(original.readFloatLE() + 1);
assert.throws(() => compare(trace[index], original, bad), /float mismatch/);
console.log('Out-of-tolerance control rejected. Synthetic host data only.');
