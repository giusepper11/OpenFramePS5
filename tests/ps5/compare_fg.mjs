// Compare validated analyze_profile.mjs reports, allowing a different pass graph.
// Usage: node tests/ps5/compare_fg.mjs baseline.json candidate.json latest.log [baseline.log]
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import {quality} from './compare_precision.mjs';

function group(name) {
    if (/^(flow\.|ffx_opticalflow_)/.test(name)) return 'Flow';
    if (/^(fg\.|ffx_frameinterpolation_)/.test(name)) return 'Interpolation';
    if (/^(layers[._])/.test(name)) return 'Layers';
    if (/^(fsr\.|ffx_fsr3upscaler_)/.test(name)) return 'Upscale';
    if (name.startsWith('present.')) return 'Present';
    assert.fail('Unclassified GPU interval '+name);
}

function timings(passes) {
    const out = {};
    for (const side of ['before','after']) {
        const sums = {Flow:0, Interpolation:0, Layers:0, Upscale:0, Present:0};
        for (const pass of passes) sums[pass.group] += pass[side+'Ms'];
        out[side+'Ms'] = Object.values(sums).reduce((a,b)=>a+b,0);
        for (const [key,value] of Object.entries(sums)) out[side+key+'Ms'] = value;
        out[side+'FgMs'] = sums.Flow+sums.Interpolation;
        assert(out[side+'FgMs']>0,'Missing frame generation timings');
    }
    out.fgSavedPercent = 100*(out.beforeFgMs-out.afterFgMs)/out.beforeFgMs;
    return out;
}

function compareSection(b,s) {
    assert.deepEqual([s.index,s.frames,s.warmup,s.timer,s.memory[2]],
                     [b.index,b.frames,b.warmup,b.timer,b.memory[2]], 'Mismatched workload');
    // The phase 3 recorder can eliminate an upload, never a shader.
    // Match names and levels to catch truncated traces or reduced workloads.
    const required = x => x.passes.filter(p=>p.name!=='fg.inputs')
        .map(p=>p.name+':'+p.level).sort();
    assert.deepEqual(required(s),required(b),'Changed shader or timing coverage');
    const intervals = new Map();
    for (const [side,section] of [['before',b],['after',s]]) {
        for (const {name,level,ms} of section.passes) {
            const key = name+':'+level;
            const row = intervals.get(key) ?? {name,level,group:group(name),beforeMs:0,afterMs:0};
            row[side+'Ms'] = ms;
            intervals.set(key,row);
        }
    }
    const passes = [...intervals.values()];
    return {index:s.index,frames:s.frames,beforeLive:b.memory[0],live:s.memory[0],
        beforePeak:b.memory[1],peak:s.memory[1],imported:s.memory[2],
        beforeFps:b.fps,afterFps:s.fps,...timings(passes),passes};
}

export function compareFg(base,candidate,log,baselineLog) {
    assert.equal(candidate.game,base.game);
    assert.equal(base.sections.length,base.game==='Hangar'?4:6);
    assert.equal(candidate.sections.length,base.sections.length);
    const sections = candidate.sections.map((s,i)=>compareSection(base.sections[i],s));
    const frames = sections.reduce((v,s)=>v+s.frames,0);
    const weighted = sections.flatMap(s=>s.passes.map(p=>({
        group:p.group,beforeMs:p.beforeMs*s.frames/frames,afterMs:p.afterMs*s.frames/frames
    })));
    const replay = text => {
        const rows = quality(text,sections);
        return rows.map(r=>({...r,withinLimits:(r.exact || r.psnrDb>48) && r.mae<0.25 && r.gt8Percent<0.1}));
    };
    return {game:base.game,frames,...timings(weighted),sections,quality:replay(log),
        baselineQuality:baselineLog===undefined ? undefined : replay(baselineLog),
        limits:[
            'FG includes optical flow and interpolation, including input and preparation intervals. Layers and presentation are separate.',
            'GPU timings are means per pair. Missing passes contribute zero. Scene drawing and display wait are excluded.',
            'Quality metrics describe each replay against its stored BMP references. They cannot establish temporal equivalence.'
        ]};
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    const args = process.argv.slice(2);
    assert([3,4].includes(args.length),'Expected baseline.json candidate.json latest.log [baseline.log]');
    const inputs = args.map((path,i)=>{
        const text = readFileSync(path,'utf8');
        return i<2 ? JSON.parse(text) : text;
    });
    console.log(JSON.stringify(compareFg(...inputs),null,2));
}
