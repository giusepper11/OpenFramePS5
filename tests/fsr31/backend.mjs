import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { spawnSync } from 'node:child_process';
import assert from 'node:assert/strict';

const sha = bytes => createHash('sha256').update(bytes).digest('hex');
const words = (...values) => Buffer.from(new Uint32Array(values).buffer);
const formats = ['r32f', 'rg32f', 'rgba32f', 'r32ui', 'rg32i'];
const stride = [4, 8, 16, 4, 8];
const groups = ['separate_images', 'images', 'ubos', 'ssbos', 'separate_samplers'];

export function image(width, height, format, data) {
    const pixel = stride[formats.indexOf(format)];
    assert(pixel && width > 0 && height > 0, 'invalid extent or format');
    const bytes = width * height * pixel;
    const buffer = data ? Buffer.from(data.buffer, data.byteOffset, data.byteLength) : Buffer.alloc(bytes);
    assert.equal(buffer.length, bytes, 'wrong image size');
    return { width, height, format, buffer };
}

export function validate(module, code) {
    assert.equal(sha(code), module.hash, 'module hash mismatch');
    assert.equal(code.readUInt32LE(), 0x07230203, 'invalid SPIR-V');
    const r = module.reflection;
    assert.equal(r.entryPoints.length, 1);
    const [entry] = r.entryPoints;
    assert(entry.mode === 'comp' && entry.name === 'CS');
    // Independently read OpExecutionMode and OpDecorate from the verified bytes.
    const slots = new Map(), sets = new Map();
    let local;
    for (let offset = 20; offset < code.length;) {
        const op = code.readUInt16LE(offset), n = code.readUInt16LE(offset + 2);
        const arg = i => code.readUInt32LE(offset + i * 4);
        assert(n && offset + n * 4 <= code.length, 'invalid instruction');
        if (op === 16 && arg(2) === 17) local = [arg(3), arg(4), arg(5)];
        if (op === 71 && arg(2) === 33) slots.set(arg(1), arg(3));
        if (op === 71 && arg(2) === 34) sets.set(arg(1), arg(3));
        offset += n * 4;
    }
    assert.deepEqual(local, entry.workgroup_size, 'workgroup mismatch');
    const expected = new Set();
    for (const [id, binding] of slots) {
        assert(sets.get(id) === 0 && !expected.has(binding), 'invalid descriptor set');
        expected.add(binding);
    }
    const bindings = [];
    groups.forEach((group, kind) => {
        for (const b of r[group] ?? []) {
            assert(b.set === 0 && !b.array && expected.delete(b.binding), 'binding mismatch');
            bindings.push({ ...b, kind });
        }
    });
    assert(!expected.size, 'missing descriptor');
    return bindings;
}

// The synchronized SCD module uses one group per tile, not one per shift.
export function validateScd(manifest) {
    assert.equal(manifest.scd?.synchronized, 'c4b6fe1bcee89fa835186492686f2a79a3ee3602ec50d99f5e96781042be77b2',
                 'regenerate modules with synchronized SCD reductions');
}

export function backend(directory, executable) {
    const manifest = JSON.parse(readFileSync(join(directory, 'modules.json')));
    validateScd(manifest);
    assert.equal(manifest.commit, '7539ae8b6568ad29ed78a753404351daf3b5cca7');
    assert.equal(manifest.inventory, sha(readFileSync(new URL('../../cmake/fsr31.sha256', import.meta.url))));
    const modules = new Map();
    for (const module of manifest.modules) {
        const code = readFileSync(join(directory, module.file));
        modules.set(module.file, { code, bindings: validate(module, code), reflection: module.reflection });
    }
    assert.equal(modules.size, 49);
    return (file, grid, resources) => {
        const module = modules.get(file);
        assert(module, 'unknown permutation ' + file);
        const { code, bindings } = module;
        assert(grid.length === 3 && grid.every(n => Number.isInteger(n) && n > 0 && n <= 65535));
        const input = [words(code.length), code, words(...grid, bindings.length)];
        const outputs = [];
        for (const b of bindings) {
            const resource = resources[b.name];
            const { width = 0, height = 0, format, buffer = Buffer.alloc(0) } = resource ?? {};
            if (b.kind !== 4) assert(resource, 'missing ' + b.name);
            if (b.kind < 2) {
                assert(formats.includes(format) && (b.format === undefined || b.format === format),
                       'incompatible format ' + b.name);
                assert.equal(format.endsWith('ui'), b.type.startsWith('u'), 'unsigned format mismatch');
                assert.equal(format === 'rg32i', b.type.startsWith('i') && !b.type.startsWith('image'),
                             'signed format mismatch');
            }
            if (b.kind === 2) assert.equal(buffer.length, b.block_size, 'constant size mismatch');
            if (b.kind === 1 || b.kind === 3) outputs.push([b.name, resource]);
            input.push(words(b.binding, b.kind, width, height, formats.indexOf(format),
                             resource?.levels ?? 1, buffer.length), buffer);
        }
        const child = spawnSync(executable, [], { input: Buffer.concat(input), maxBuffer: 128 << 20 });
        if (child.error) throw child.error;
        assert(child.status === 0 && !child.stderr.length, file + ': ' + child.stderr + (child.signal ?? ''));
        let offset = 0;
        const result = {};
        for (const [name, resource] of outputs) {
            const end = offset + resource.buffer.length;
            result[name] = { ...resource, buffer: child.stdout.subarray(offset, end) };
            offset = end;
        }
        if (child.stdout.length !== offset) {
            const extra = Math.max(0, child.stdout.length - offset);
            throw Error(file + ' unexpected readback size. ' + child.stdout.toString('utf8', 0, extra));
        }
        const history = result.rw_optical_flow_scd_previous_histogram;
        if (history) {
            assert.equal(history.buffer.length, 9*256*4);
            for (let tile = 0; tile < 9; ++tile) {
                let sum = 0;
                for (let bin = 0; bin < 256; ++bin) {
                    const p = history.buffer.readFloatLE((tile*256+bin)*4);
                    assert(p > 0 && p <= 1, 'invalid SCD probability');
                    sum += p;
                }
                assert(Math.abs(sum-1) <= 1e-6, 'unnormalized SCD histogram ' + tile + ': ' + sum);
            }
        }
        return result;
    };
}
