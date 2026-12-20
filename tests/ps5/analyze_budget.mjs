// Validate a complete automatic SP_BUDGET=2 run against the viewer profile.
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {parse} from './analyze_profile.mjs';

const [game,trace,profile]=process.argv.slice(2);
const data=parse(readFileSync(profile,'utf8'),game);
const [header,...lines]=readFileSync(trace,'utf8').trimEnd().split(/\r?\n/);
const keys=header.split('\t');
assert.equal(keys.join(' '),'us stage pool alignment status direct_rc largest flex_rc flexible limit live peak denied trial_handles');
let last=-1;
const rows=lines.map(line=>{
    const fields=line.split('\t');
    assert.equal(fields.length,keys.length);
    const r={};
    keys.forEach((k,i)=>{
        if(k==='stage'||k==='status') r[k]=fields[i];
        else {
            assert.match(fields[i],/^-?\d+$/);
            r[k]=Number(fields[i]);
            assert(Number.isSafeInteger(r[k]));
        }
    });
    assert(r.us>=last && r.alignment===65536 && r.live>=0 && r.peak>=r.live);
    last=r.us;
    if(r.status==='ok') assert(r.direct_rc===0 && r.pool>0 && r.largest>=0 && r.largest<=r.pool);
    else {
        assert.equal(r.largest,-1);
        assert.equal(r.status,r.pool<=0?'no-pool':r.direct_rc?'error':'invalid');
    }
    assert(r.flex_rc ? r.flexible===-1 : r.flexible>=-1);
    return r;
});
const stages=rows.map(r=>r.stage);
assert.deepEqual(stages.slice(0,2),['startup','before-effects']);
const trials=rows.slice(2,6);
assert.equal(trials.length,4);
trials.forEach((r,i)=>{
    assert.equal(r.limit,(32*2**i)*1048576);
    assert(r.live===0 && r.trial_handles===0 && r.peak<=r.limit);
    assert(r.stage==='rejected' ? r.denied>r.limit-r.peak :
        r.stage==='constructed' && r.denied===0);
});
assert.equal(stages[6],'reference');
assert.deepEqual(stages.slice(-3),['completed','before-release','teardown']);
if (data.compact) {
    assert.equal(trials.at(-1).stage,'constructed','Compact startup rejected');
    for (const r of rows.slice(6,-1)) {
        assert.equal(r.limit,data.limit,'Missing active compact limit');
        assert(r.live>0 && r.peak<=data.limit && r.denied===0,'Compact run exceeded budget');
    }
    assert.equal(rows.at(-1).live,0);
}
const playback=rows.slice(7,-3);
assert(playback.length>=2 && playback.every(r=>r.stage==='playback' && r.live>0));
const valid=playback.filter(r=>r.status==='ok');
const sections=data.sections.map(s=>({index:s.index,fps:s.fps,live:s.memory[0],peak:s.memory[1],
    ...(data.compact && {flowMs:s.flowMs,fgMs:s.fgMs,presentMs:s.presentMs,totalMs:s.totalMs,
        imported:s.memory[2]})}));
for(const s of sections) assert(playback.some(r=>r.live===s.live && r.peak===s.peak));
console.log(JSON.stringify({game,sections,trials,observations:playback.length,valid:valid.length,
    ...(data.compact && {compact:true,limit:data.limit,peak:Math.max(...rows.slice(6).map(r=>r.peak))}),
    minimumPlaybackBlock:valid.length?Math.min(...valid.map(r=>r.largest)):null,
    checkpoints:rows.filter(r=>!['playback','constructed','rejected'].includes(r.stage))},null,2));
