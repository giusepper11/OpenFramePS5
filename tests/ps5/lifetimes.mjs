// Usage: node tests/ps5/lifetimes.mjs <validated profile.json> [...]
// Restrict proposals to known single-level scratch images with matching
// formats and dimensions in the viewers' 1080p -> UHD preset. The byte count
// alone cannot establish that two image descriptions are compatible.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const formats = {
    'UHD RGBA32F': ['fsr.OUTPUT', 'fg.RESULT'],
    'UHD R32F': ['fsr.LOCKS', 'fg.MASK'],
    '1080p R32F': ['fsr.DEPTH', 'fsr.REACTIVE', 'fsr.COMPOSITION',
        'fsr.DILATED_DEPTH', 'fsr.FAR_DEPTH', 'fsr.INSTABILITY', 'fg.Z'],
    '1080p RG32F': ['fsr.MOTION', 'fsr.DILATED_MOTION', 'fg.MOTION',
        'fg.MV', 'fg.DISOCCLUSION'],
    '1080p R32U': ['fsr.RECONSTRUCTED', 'fg.LAST_DEPTH', 'fg.MID_DEPTH',
        'fg.X', 'fg.Y', 'layers.NEAR_MAP', 'layers.FAR_MAP']
};

// temporal_commit, flow_commit, fg_commit and the optional layer depth
// exchange rotate these slots. Keep both sides live across submissions.
function history(key) {
    return /^fsr\.((OLD_)?(ACCUM|LUMA|INTERNAL|HISTORY)|FRAME_INFO)$/.test(key)
        || /^flow\.(COLOR|PREV_HIST|SCD|(LUMA|PREV)_\d+)$/.test(key)
        || ['fg.COUNTERS', 'fg.PREVIOUS', 'fg.DEPTH', 'layers.OLD_DEPTH'].includes(key);
}

export function lifetimeSection(section) {
    const { resources, passes, memory, index } = section;
    const order = passes.map(p => p.name + ':' + p.level);
    assert.equal(order.length, new Set(order).size, 'Ambiguous interval order');
    const rows = Object.entries(resources).map(([key, {bytes, refs}]) => {
        const hits = passes.flatMap((p, i) => p.names.includes(key) ? [i] : []);
        assert.equal(hits.length, refs, key);
        const format = Object.keys(formats).find(f => formats[f].includes(key));
        const kind = history(key) ? 'history' : format ? 'scratch' : 'reserved';
        return {key, bytes, refs, kind, format, first:hits.at(0) ?? null, last:hits.at(-1) ?? null};
    });
    assert.equal(rows.reduce((n, r) => n + r.bytes, 0), memory[0], 'Live bytes mismatch');
    // Greedy interval partitioning in GPU command order, never reusing a
    // slot within the same pass. Each resource enters at most one chain.
    const pools = [];
    const scratch = rows.filter(r => r.refs && r.kind === 'scratch');
    for (const r of scratch.sort((a,b) => a.first - b.first)) {
        const match = pools.find(c => c.format === r.format && c.bytes === r.bytes && c.last < r.first);
        if (!match) pools.push({format:r.format, bytes:r.bytes, last:r.last, chain:[r.key]});
        else {
            match.chain.push(r.key);
            match.last = r.last;
        }
    }
    const candidates = pools.filter(c => c.chain.length > 1);
    const hypotheticalBytes = candidates.reduce((n,c) => n + c.bytes * (c.chain.length - 1), 0);
    const unreferencedBytes = rows.reduce((n,r) => n + (r.refs ? 0 : r.bytes), 0);
    return {index, order, rows, candidates, hypotheticalBytes, unreferencedBytes};
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    assert(process.argv.length >= 3, 'Supply JSON files from analyze_profile.mjs');
    const reports = process.argv.slice(2).map(path => {
        const {game, sections} = JSON.parse(readFileSync(path, 'utf8'));
        return {game, sections:sections.map(lifetimeSection)};
    });
    console.log(JSON.stringify({
        scope: 'Zero-based inclusive indices into order, first measured non-reset pair of each section.',
        limits: [
            'References include clears and full allocations shared by mip views. Unreferenced slots may rotate or serve other modes.',
            'Candidates require matching Vulkan usage, memory requirements and alignment, explicit synchronization, fresh initialization and single ownership.',
            'Verify reset, mode switches, fallback, readback and exact pixel parity before reuse. Hypothetical bytes are not measured savings.'
        ],
        reports
    }, null, 2));
}
