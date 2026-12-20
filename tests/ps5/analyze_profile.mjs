// Validate a complete SP_PROFILE run before emitting normalized JSON.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';

export const compactLimit = 256*1048576;

function number(value) {
    assert.match(value, /^\d+$/);
    const n = Number(value);
    assert(Number.isSafeInteger(n));
    return n;
}

function checkSection(s) {
    const uses = new Map();
    const [live, peak, imported] = s.memory;
    const [frames, valid, bits, ps] = s.timer;
    assert.equal(frames, s.frames);
    assert.equal(valid, frames, 'Missing GPU timestamps');
    assert(bits > 0 && bits <= 64 && ps > 0);
    assert(live > 0 && live <= peak && imported > 0);
    assert.equal([...s.resources.values()].reduce((a,b) => a + b.bytes, 0), live);
    assert.equal(s.passes.size, s.bindings.size);
    const stable=s.passes.has('compact.resolve:0');
    const compact=stable || s.passes.has('bypass:0');
    if (stable) {
        assert(!s.passes.has('bypass:0'));
        const names=s.bindings.get('compact.resolve:0')?.names;
        for (const slot of ['fg.PREVIOUS','fg.DEPTH','fg.MOTION','compact.OLD_DEPTH','compact.PARAMS'])
            assert(names?.includes(slot),'Missing compact input '+slot);
    }
    const pair=s.passes.has('present.pair:0');
    if (pair) {
        assert(stable && !s.passes.has('present.mid:0') && !s.passes.has('present.real:0'));
        const names=s.bindings.get('present.pair:0')?.names;
        for (const slot of ['fg.PREVIOUS','fg.RESULT','flow.COLOR','present.HUD'])
            assert(names?.includes(slot),'Missing paired input '+slot);
    } else {
        for (const key of ['present.mid:0','present.real:0'])
            assert(s.passes.has(key), key);
    }
    if (compact) {
        assert(peak<=compactLimit,'Compact peak exceeds 256 MiB');
        for (const key of [...s.resources.keys(),...s.passes.keys()])
            assert(!/^(fsr\.|rcas\.|ffx_fsr3upscaler_)/.test(key),'Unexpected temporal path '+key);
        for (const key of ['fg.inputs:0','flow.prepare:0','fg.prepare:0',
            'ffx_frameinterpolation_pass.forward.spv:0','ffx_opticalflow_prepare_luma_pass.base.spv:0'])
            assert(s.passes.has(key),key);
        for (const [pass,resource] of [[stable?'compact.resolve':'bypass','flow.COLOR'],['fg.inputs','fg.DEPTH'],
            ['fg.inputs','fg.MOTION'],[pair?'present.pair':'present.mid','fg.RESULT'],
            [pair?'present.pair':'present.real','flow.COLOR']])
            assert(s.bindings.get(pass+':0')?.names.includes(resource),pass+' missing '+resource);
    } else assert(s.passes.has('fsr.inputs:0'),'fsr.inputs:0');
    if (!s.passes.has('fg.inputs:0')) {
        const reconstruction = 'ffx_frameinterpolation_reconstruct_and_dilate_pass.forward.spv:0';
        for (const name of ['fsr.DEPTH','fsr.MOTION']) {
            assert(s.bindings.get('fsr.inputs:0')?.names.includes(name),name);
            assert(s.bindings.get(reconstruction)?.names.includes(name),'Missing shared '+name);
        }
    }
    for (const [key, pass] of s.passes) {
        const binding = s.bindings.get(key);
        assert(binding, key);
        const {names, bytes, shared} = binding;
        assert.equal(new Set(names).size, names.length);
        let total = 0, reused = 0;
        for (const name of names) {
            const res = s.resources.get(name);
            assert(res, name);
            total += res.bytes;
            if (res.refs > 1) reused += res.bytes;
            uses.set(name, (uses.get(name) || 0) + 1);
        }
        assert.equal(total, bytes, key);
        assert.equal(reused, shared, key);
        Object.assign(pass, binding);
    }
    for (const [name, item] of s.resources)
        assert.equal(uses.get(name) || 0, item.refs, name);
    const {bindings, passes, resources, ...meta} = s;
    return {...meta, fps: 2e6*s.frames/s.elapsed, passes: [...passes.values()],
        resources: Object.fromEntries(resources)};
}

export function parse(text, game) {
    assert(['Sponza','Hangar'].includes(game));
    const expected = game === 'Sponza' ? 6 : 4;
    const rows = text.trimEnd().split(/\r?\n/);
    assert.equal(rows.pop(), 'complete\t'+expected);
    let s;
    const sections = [];
    for (const row of rows) {
        const [type, ...v] = row.split('\t');
        if (type === 'section') {
            const [index, frames, warmup, elapsed] = v.map(number);
            assert.equal(index, sections.length+1);
            assert.equal(frames, expected === 6 ? 210 : 150);
            assert.equal(warmup, 30);
            assert(elapsed > 0);
            s = {index, frames, warmup, elapsed, passes:new Map(), bindings:new Map(), resources:new Map()};
            sections.push(s);
        } else if (type === 'timer' || type === 'mem_total') {
            const field = type === 'timer' ? 'timer' : 'memory';
            assert(!s[field]);
            assert.equal(v.length, field === 'timer' ? 4 : 3);
            s[field] = v.map(number);
        } else if (type === 'mem_resource') {
            const key = v[0]+'.'+v[1];
            assert(!s.resources.has(key));
            s.resources.set(key, {bytes:number(v[2]), refs:number(v[3])});
        } else {
            const name = v[0], level = number(v[1]), key = name+':'+level;
            if (type === 'gpu') {
                const [count, ns, min, max] = v.slice(2).map(number);
                assert(!s.passes.has(key));
                assert(count === s.frames && min*count <= ns && ns <= max*count, key);
                s.passes.set(key, {name, level, count, ns, min, max, ms: ns/count/1e6});
            } else {
                assert.equal(type, 'mem_pass');
                assert(!s.bindings.has(key));
                s.bindings.set(key, {bytes:number(v[2]), shared:number(v[3]),
                    names:v[4] ? v[4].split(',') : []});
            }
        }
    }
    assert.equal(sections.length, expected);
    const stable=sections[0].passes.has('compact.resolve:0');
    const bypass=sections[0].passes.has('bypass:0');
    const compact=stable || bypass;
    assert(sections.every(s=>s.passes.has('present.pair:0')===sections[0].passes.has('present.pair:0') &&
        s.passes.has('bypass:0')===bypass &&
        s.passes.has('compact.resolve:0')===stable),'Mixed profile types');
    const checked=sections.map(checkSection);
    if (!compact) return {game,sections:checked};
    for (const s of checked) {
        const sum=pattern=>s.passes.reduce((ms,p)=>pattern.test(p.name)?ms+p.ms:ms,0);
        if (stable) s.resolveMs=sum(/^compact\.resolve$/);
        s.flowMs=sum(/^(flow\.|ffx_opticalflow_)/);
        s.fgMs=s.flowMs+sum(/^(fg\.|ffx_frameinterpolation_)/);
        s.presentMs=sum(/^present\./);
        s.totalMs=sum(/./);
    }
    return {game,compact:true,limit:compactLimit,sections:checked};
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href)
    console.log(JSON.stringify(parse(readFileSync(process.argv[3],'utf8'), process.argv[2]),null,2));
