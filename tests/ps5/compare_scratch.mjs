// Compare two validated profile reports for the same UHD viewer.
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {lifetimeSection} from './lifetimes.mjs';

const [base, candidate] = process.argv.slice(2).map(f => JSON.parse(readFileSync(f,'utf8')));
assert.equal(candidate.game, base.game);
assert.equal(candidate.sections.length, base.sections.length);
const removed = ['fsr.OUTPUT','readback.STAGING','readback.ENCODED'];
if (base.game === 'Hangar') removed.push('layers.NEAR_MAP','layers.FAR_MAP','layers.OLD_DEPTH');
const gpu = section => section.passes.reduce((m,p) => m+p.ms,0);
const sections = candidate.sections.map((s,i) => {
    const b = base.sections[i];
    assert.deepEqual([s.index,s.frames,s.warmup,s.memory[2]], [b.index,b.frames,b.warmup,b.memory[2]]);
    const lifetime = lifetimeSection(b);
    const find = name => lifetime.rows.find(r => r.key === name);
    assert(find('fsr.OUTPUT').last < find('fg.RESULT').first);
    const saved = b.memory[0] - s.memory[0];
    assert.equal(saved, removed.reduce((n,key) => n+b.resources[key].bytes,0));
    for (const key of removed) assert(!s.resources[key],key);
    for (const [name,resource] of Object.entries(s.resources))
        assert.equal(resource.bytes,b.resources[name].bytes,name);
    assert.equal(b.passes.length,s.passes.length);
    s.passes.forEach((p,j) => {
        const old = b.passes[j];
        assert.equal(old.name,p.name);
        assert.equal(old.level,p.level);
        assert.equal(old.bytes,p.bytes);
        const expected = old.names.map(name => name === 'fsr.OUTPUT' ? 'fg.RESULT' : name);
        assert.deepEqual([...p.names].sort(),expected.sort());
    });
    return {index:s.index, frames:s.frames, saved, peakSaved:b.memory[1]-s.memory[1],
        live:s.memory[0], peak:s.memory[1], beforeMs:gpu(b), afterMs:gpu(s),
        beforeFps:b.fps, afterFps:s.fps};
});
console.log(JSON.stringify({game:base.game, removed, sections},null,2));
