// node tests/ps5/compare_compact.mjs GAME FULL_PROFILE COMPACT_PROFILE QUALITY
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {parse} from './analyze_profile.mjs';
import {quality} from './compare_precision.mjs';

const [game,full,compact,log]=process.argv.slice(2);
const read=path=>readFileSync(path,'utf8');
const base=parse(read(full),game), candidate=parse(read(compact),game);
assert(!base.compact && candidate.compact);
const errors=quality(read(log),candidate.sections);
function metrics(s) {
    const sum=pattern=>s.passes.reduce((ms,p)=>ms+(pattern.test(p.name)?p.ms:0),0);
    return {fps:s.fps,liveMiB:s.memory[0]/1048576,peakMiB:s.memory[1]/1048576,
        externalMiB:s.memory[2]/1048576,flowMs:sum(/^(flow\.|ffx_opticalflow_)/),
        presentMs:sum(/^present\./),totalMs:sum(/./)};
}
const sections=candidate.sections.map((s,i)=>{
    const before=metrics(base.sections[i]), after=metrics(s);
    assert.equal(base.sections[i].frames,s.frames);
    assert.equal(base.sections[i].warmup,s.warmup);
    return {index:s.index,before,after,errors:errors.filter(row=>row.index===s.index)};
});
console.log(JSON.stringify({game,sections},null,2));
