// Independent double-precision scene score for the synthetic 128x128 profile.
import assert from 'node:assert/strict';
import { backend, image } from './backend.mjs';

const [directory, executable] = process.argv.slice(2);
const dispatch = backend(directory, executable);
const kernel = [0.20056541, 0.17699835, 0.12164907, 0.065114059, 0.027143577, 0.0088122291];

function filter(bins, shift) {
    const values = Array.from({length:256}, (_, i) => {
        const center = i+shift;
        let sum = 1;
        if (center >= 0 && center < 256) for (let j = -5; j <= 5; ++j)
            sum += bins[Math.min(255, Math.max(0, center+j))]*kernel[Math.abs(j)];
        return sum;
    });
    const total = values.reduce((a,b) => a+b);
    return values.map(x => x/total);
}

function score(before, after) {
    return Math.min(...[-1,0,1].map(shift => after.reduce((total, bins, tile) => {
        const a = filter(bins, shift), b = filter(before[tile], 0);
        const d = a.reduce((sum, x, i) => sum + (x-b[i])*Math.log(x/b[i]), 0);
        return total + Math.trunc(-Math.expm1(-d)*1e6/9);
    }, 0)));
}

function external(frame) {
    return Array.from({length:9}, (_, tile) => {
        const bins = new Uint32Array(256);
        // The shader reads four pixels at a time across each 42-column tile.
        for (let j = 0; j < 42; ++j) for (let i = 0; i < 44; ++i) {
            const x = ((tile%3*42+i)>>1) + (frame === 2 ? 2 : 0);
            const y = ((Math.floor(tile/3)*42+j)>>1);
            const object = x >= 16+frame*4 && x < 32+frame*4 && y >= 16 && y < 48;
            ++bins[object ? 96 : x === 17 ? 255 : ((x>>3) ^ (y>>3)) & 1 ? 153 : 51];
        }
        return bins;
    });
}

function peaks(n) {
    const bins = new Uint32Array(256);
    bins[40] = 1848-n;
    bins[180] = n;
    return Array(9).fill(bins);
}

function run(bins, previous = image(2304,1,'r32f')) {
    return dispatch('ffx_opticalflow_compute_scd_divergence_pass.base.spv', [9,1,1], {
        rw_optical_flow_scd_histogram: image(2304,1,'r32ui', new Uint32Array(bins.flatMap(b => [...b]))),
        rw_optical_flow_scd_previous_histogram: previous,
        rw_optical_flow_scd_temp: image(3,1,'r32ui'),
        rw_optical_flow_scd_output: image(3,1,'r32ui')
    });
}

for (const [before, after, expected] of [
    [external(0),external(1),61117], [external(1),external(2),35755],
    [peaks(0),peaks(321),449370], [peaks(0),peaks(322),450702],
    [peaks(0),peaks(1848),999927], [peaks(0),peaks(0),0]
]) {
    assert.equal(score(before, after), expected);
    const first = run(before);
    assert.equal(first.rw_optical_flow_scd_output.buffer.readUInt32LE(), 0);
    const result = run(after, first.rw_optical_flow_scd_previous_histogram);
    const output = result.rw_optical_flow_scd_output.buffer;
    assert.equal(output.readFloatLE(), Math.fround(expected*Math.fround(1e-6)));
    assert.equal(output.readUInt32LE(4), Number(expected > 450000));
    assert.equal(output.readUInt32LE(8), 0);
    console.log('SCD score in millionths', expected);
}
