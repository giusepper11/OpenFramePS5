// node tests/ps5/analyze_embedded.mjs Sponza|Hangar DIRECTORY [DIRECTORY ...]
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';

const [game,...dirs]=process.argv.slice(2);
assert(['Sponza','Hangar'].includes(game));
assert(dirs.length>0,'Supply at least one capture directory');
const seen=new Set();

function analyze(dir){
    const hangar=game==='Hangar', n=hangar?4:6, pairs=hangar?150:210;
    const file=name=>readFileSync(join(dir,name));
    const rows=name=>file(name).toString().trim().split(/\r?\n/).map(s=>s.split('\t'));
    const profile=rows('profile.tsv'), budget=rows('budget.tsv'), pace=file('pace.bin');
    const digest=createHash('sha256').update(pace).digest('hex');
    assert(!seen.has(digest),'Duplicate pace capture');
    seen.add(digest);
    assert.equal(profile.length,2*n+1);
    assert.deepEqual(profile.at(-1),['complete',String(n)]);
    assert.equal(budget.at(-1)[1],'teardown');
    assert.deepEqual(budget.filter(r=>r[1].startsWith('planned-')).map(r=>r[1]),
        ['planned-reject','planned-reject','planned-reject','planned-fit']);
    assert(!budget.some(r=>r[1].includes('fail')));
    const completed=budget.find(r=>r[1]==='completed');
    assert(completed);
    assert.equal(pace.subarray(0,4).toString(),'OSP1');
    const count=pace.readUInt32LE(4), size=pace.readUInt32LE(8);
    assert.equal(size,200);
    assert.equal(pace.readUInt32LE(12),0);
    assert.equal(pace.length,16+count*size);
    const perSection=2*(pairs+30)-1;
    assert.equal(count,n*perSection);
    const flips=Array.from({length:count},(_,i)=>{
        const word=j=>Number(pace.readBigUInt64LE(16+i*size+8*j));
        const observed=word(7),raw=word(9),input=word(5),submit=word(6);
        const time=raw && raw<=observed && observed-raw<50000?raw:observed;
        assert.equal(word(0),word(11));
        assert.equal(word(0),i+1);
        assert(input<=submit && submit<=time && time<=observed);
        return {section:word(2),kind:word(3),time,input,reset:word(4),fallback:time!==raw};
    });
    function stats(a){
        a.sort((x,y)=>x-y);
        const p=q=>a[Math.ceil(q*a.length)-1]/1000;
        return {medianMs:p(.5),p95Ms:p(.95),maxMs:p(1)};
    }
    const sections=[];
    for(let i=0;i<n;i++){
        const [key,index,frames,warmup,elapsed]=profile[2*i];
        assert.equal(key,'section');
        assert.deepEqual([+index,+frames,+warmup],[i+1,pairs,30]);
        const gpu=profile[2*i+1];
        assert.equal(gpu[0],'embedded');
        const [samples,fg,present,sdk,viewer,depth,peak]=gpu.slice(1).map(Number);
        assert.equal(samples,pairs);
        assert([fg,present,sdk,viewer,depth].every(x=>Number.isSafeInteger(x) && x>0));
        assert.equal(peak,sdk+viewer+depth);
        assert.equal(peak,+completed[11]);
        assert(peak<=256*1048576);
        const all=flips.slice(i*perSection,(i+1)*perSection);
        all.forEach((f,j)=>{
            assert.equal(f.section,i+1);
            assert.equal(f.kind,j%2);
            assert.equal(!!f.reset,j===0);
        });
        const measured=all.slice(59);
        assert.equal(measured.length,pairs*2);
        assert.equal(measured.at(-2).time-all[57].time,+elapsed);
        const intervals=measured.map((f,j)=>f.time-all[j+58].time);
        assert(intervals.every(t=>t>0));
        const latency=k=>stats(measured.filter(f=>f.kind===k).map(f=>f.time-f.input));
        sections.push({index:i+1,fps:2e6*pairs/elapsed,fgMs:fg/1e6/pairs,presentMs:present/1e6/pairs,
            totalMs:(fg+present)/1e6/pairs,sdk,viewer,depth,peak,intervals:stats(intervals),
            over25ms:intervals.filter(t=>t>25000).length,sampleToMid:latency(1),sampleToReal:latency(0)});
    }
    return {game,count,fallback:flips.filter(f=>f.fallback).length,sections};
}

function spread(values){
    values.sort((a,b)=>a-b);
    const mid=Math.floor(values.length/2);
    return {min:values[0],median:(values[mid]+values[values.length-1-mid])/2,max:values.at(-1)};
}

function summarize(runs){
    const sections=runs[0].sections.map(({index,sdk,viewer,depth,peak},i)=>{
        const samples=runs.map(run=>run.sections[i]);
        for(const s of samples){
            assert.deepEqual([s.sdk,s.viewer,s.depth],[sdk,viewer,depth],
                'Incompatible allocation profiles');
        }
        return {index,peak,
            fps:spread(samples.map(s=>s.fps)),
            gpuMsPerPair:spread(samples.map(s=>s.totalMs)),
            runP95IntervalMs:spread(samples.map(s=>s.intervals.p95Ms)),
            medianSampleToMidMs:spread(samples.map(s=>s.sampleToMid.medianMs)),
            medianSampleToRealMs:spread(samples.map(s=>s.sampleToReal.medianMs)),
            over25ms:samples.reduce((sum,s)=>sum+s.over25ms,0)};
    });
    return {game,runCount:runs.length,sections,runs};
}

const runs=dirs.map(analyze);
const report=runs.length===1?runs[0]:summarize(runs);
console.log(JSON.stringify(report,null,2));
if(runs.length>1 && runs.some(r=>r.fallback || r.sections.some(s=>s.over25ms))){
    console.error('Repeated run failed pacing or timestamp checks');
    process.exitCode=1;
}
