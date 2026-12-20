// Compare two validated UHD reports emitted by analyze_profile.mjs.
// Usage: node tests/ps5/compare_precision.mjs baseline.json candidate.json [latest.log] [--slots=fg.RESULT,fg.COLOR]
// List only expected allocation size changes. Small mip placeholders may keep the same alignment.
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';

const sum = (rows, field) => rows.reduce((n,row) => n + row[field], 0);
const percent = (old, value) => old ? 100*(old-value)/old : null;

function compareSection(b,s) {
    assert.deepEqual([s.index,s.frames,s.warmup,s.timer,s.memory[2]],
                     [b.index,b.frames,b.warmup,b.timer,b.memory[2]], 'Mismatched workload');
    assert.deepEqual(Object.keys(b.resources).sort(), Object.keys(s.resources).sort());
    const changes = [];
    for (const [name,old] of Object.entries(b.resources)) {
        const item = s.resources[name];
        assert.equal(item.refs,old.refs,name);
        if (item.bytes === old.bytes) continue;
        assert(item.bytes > 0 && item.bytes < old.bytes, name);
        changes.push({name, refs:item.refs, before:old.bytes, after:item.bytes,
            saved:old.bytes-item.bytes, savedPercent:percent(old.bytes,item.bytes)});
    }
    for (const [a,z] of [['flow.COLOR','fg.PREVIOUS'],['fsr.INTERNAL','fsr.OLD_INTERNAL'],
                        ['fsr.HISTORY','fsr.OLD_HISTORY'],['fsr.LUMA','fsr.OLD_LUMA'],
                        ['fsr.ACCUM','fsr.OLD_ACCUM']]) {
        assert.equal(s.resources[a].bytes,s.resources[z].bytes,'Mismatched rotating pair '+a);
    }
    const saved = b.memory[0]-s.memory[0];
    assert.equal(sum(changes,'saved'),saved,'Unaccounted allocation change');
    assert.equal(s.passes.length,b.passes.length);
    const passes = s.passes.map((p,i) => {
        const old = b.passes[i];
        assert.deepEqual([p.name,p.level,p.count,[...p.names].sort()],
                         [old.name,old.level,old.count,[...old.names].sort()]);
        const expected = sum(changes.filter(c => p.names.includes(c.name)), 'saved');
        assert.equal(old.bytes-p.bytes,expected,p.name);
        return {name:p.name, level:p.level, beforeBytes:old.bytes, afterBytes:p.bytes,
            savedBytes:expected, beforeMs:old.ms, afterMs:p.ms};
    });
    const before = sum(passes,'beforeBytes'), after = sum(passes,'afterBytes');
    assert.equal(before-after,changes.reduce((v,r) => v+r.saved*r.refs,0));
    return {index:s.index,frames:s.frames,beforeLive:b.memory[0],live:s.memory[0],saved,
        savedPercent:percent(b.memory[0],s.memory[0]),beforePeak:b.memory[1],peak:s.memory[1],
        peakSaved:b.memory[1]-s.memory[1],beforeMs:sum(passes,'beforeMs'),afterMs:sum(passes,'afterMs'),
        beforeFps:b.fps,afterFps:s.fps,changes,passes,
        referencedBytes:{before,after,saved:before-after,savedPercent:percent(before,after)}};
}

export function quality(log,sections) {
    const pixels=3840*2160, channels=pixels*3;
    const rows = [];
    for (const line of log.split(/\r?\n/)) {
        if (!line.includes('quality section=') || !line.includes(' kind=')) continue;
        const match = line.match(/quality section=(\d+) kind=(real|mid) diff=(\d+) rgb_sum=(\d+) rgb_sumsq=(\d+) max=(\d+) gt2=(\d+) gt8=(\d+)/);
        assert(match,'Missing quality metrics: '+line);
        const index=Number(match[1]), kind=match[2];
        const [diff,abs,squared,max,gt2,gt8] = match.slice(3).map(Number);
        assert(index>=1 && index<=sections.length && !rows.some(r=>r.index===index && r.kind===kind));
        assert(gt8<=gt2 && gt2<=diff && diff<=pixels && max<=255);
        assert(max<=abs && abs<=3*diff*max && abs<=squared && squared<=abs*max);
        assert.equal(gt2>0,max>2);
        assert.equal(gt8>0,max>8);
        const mae=abs/channels, rmse=Math.sqrt(squared/channels);
        rows.push({index,kind,diff,gt2,gt8,max,mae,rmse,
            psnrDb:rmse ? 20*Math.log10(255/rmse) : null, exact:diff===0,
            gt2Percent:100*gt2/pixels,gt8Percent:100*gt8/pixels});
    }
    assert.equal(rows.length,sections.length*2,'Incomplete quality replay');
    return rows;
}

export function comparePrecision(base,candidate,log) {
    assert.equal(candidate.game,base.game);
    assert.equal(base.sections.length,base.game==='Hangar'?4:6);
    assert.equal(candidate.sections.length,base.sections.length);
    const sections = candidate.sections.map((s,i) => compareSection(base.sections[i],s));
    const first = sections[0];
    for (const section of sections) {
        assert.deepEqual(section.changes,first.changes);
        assert.deepEqual(section.referencedBytes,first.referencedBytes);
    }
    const count = sum(sections,'frames');
    const mean = key => sections.reduce((v,s) => v+s.frames*s[key],0)/count;
    return {game:base.game,frames:count,beforeMs:mean('beforeMs'),afterMs:mean('afterMs'),
        saved:first.saved,savedPercent:first.savedPercent,referencedBytes:first.referencedBytes,
        limits:[
            'Allocation deltas alone cannot identify image formats. Confirm precision with the build configuration.',
            'Referenced bytes count each allocation once per pass and again at each reuse. This is a footprint proxy, not measured bandwidth.',
            'Timing aggregates cannot establish frame pacing, visual stability or statistical significance.'
        ],sections,quality:log===undefined ? undefined : quality(log,sections)};
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    const args=process.argv.slice(2);
    const slots=args.at(-1)?.startsWith('--slots=') ? args.pop().slice(8).split(',') : null;
    assert([2,3].includes(args.length),'Expected baseline.json candidate.json [latest.log] [--slots=...]');
    const inputs = args.slice(0,2).map(path=>JSON.parse(readFileSync(path,'utf8')));
    const report=comparePrecision(...inputs,args[2] && readFileSync(args[2],'utf8'));
    if (slots) assert.deepEqual(report.sections[0].changes.map(c=>c.name).sort(),slots.sort());
    console.log(JSON.stringify(report,null,2));
}
