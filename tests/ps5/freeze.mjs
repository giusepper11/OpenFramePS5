// Run only the independent host dispatcher. Never consume candidate output.
import { createHash } from 'node:crypto';
import { writeFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { backend } from '../fsr31/backend.mjs';
import { sequence } from '../fsr31/sequence.mjs';

const [modules, executable, destination] = process.argv.slice(2);
const dispatch = backend(modules, executable);
function capture() {
    const frames = [];
    for (const mode of ['aa', 'upscale']) {
        const side = mode === 'aa' ? 64 : 128;
        let first, count = 0;
        sequence(mode, (record, inputs) => {
            const result = dispatch(record.file, record.groups, inputs);
            const image = result.rw_upscaled_output;
            if (image) {
                assert.equal(record.id, ++count);
                assert.equal(record.reset, count === 1 || count === 4);
                assert.equal(image.format, 'rgba32f');
                assert.equal(image.width, side);
                assert.equal(image.height, side);
                if (count === 1) first = image.buffer;
                if (count === 4) assert.deepEqual(image.buffer, first);
                for (let i = 0; i < image.buffer.length; i += 4)
                    assert(Number.isFinite(image.buffer.readFloatLE(i)));
                frames.push(image.buffer);
            }
            return result;
        }, true);
        assert.equal(count, 4);
    }
    return Buffer.concat(frames);
}
const bytes = capture();
assert.deepEqual(capture(), bytes);
assert.equal(bytes.length, 1310720);
writeFileSync(destination, bytes, {flag: 'wx'});
console.log(createHash('sha256').update(bytes).digest('hex'), destination);
