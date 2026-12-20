import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import {mkdtempSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {test} from 'node:test';
import {fileURLToPath} from 'node:url';

const script=fileURLToPath(new URL('./analyze_embedded.mjs',import.meta.url));
const run=(...dirs)=>spawnSync(process.execPath,[script,'Hangar',...dirs],{encoding:'utf8'});

// Synthetic OSP1 tour, with one real reset followed by 179 pairs per mode.
function capture(t,ms,{depth=10,fallback=false,interval=16683}={}){
    const dir=mkdtempSync(join(tmpdir(),'openframe-'));
    t.after(()=>rmSync(dir,{recursive:true,force:true}));
    const pace=Buffer.alloc(16+1436*200);
    pace.write('OSP1');
    pace.writeUInt32LE(1436,4);
    pace.writeUInt32LE(200,8);
    const profile=[], peak=120+depth;
    for(let i=0;i<4;i++){
        profile.push(['section',i+1,150,30,300*interval],
            ['embedded',150,ms*150e6,150e6,100,20,depth,peak]);
        for(let j=0;j<359;j++){
            const k=i*359+j, time=ms*1000000+k*interval;
            const row=[k+1,2,i+1,j%2,Number(j===0),time-20000-(j%2?0:interval),
                time-100,time+100,1,fallback && k===60?0:time,0,k+1];
            row.forEach((v,w)=>pace.writeBigUInt64LE(BigInt(v),16+k*200+w*8));
        }
    }
    const save=(name,rows)=>writeFileSync(join(dir,name),rows.map(r=>r.join('\t')).join('\n'));
    save('profile.tsv',[...profile,['complete',4]]);
    save('budget.tsv',[[1,'planned-reject'],[2,'planned-reject'],[3,'planned-reject'],
        [4,'planned-fit'],[5,'completed',...Array(9).fill(0),peak],[6,'teardown']]);
    writeFileSync(join(dir,'pace.bin'),pace);
    return dir;
}

test('preserves single-run output and summarizes independent tours by mode',t=>{
    const a=capture(t,3), b=capture(t,5), c=capture(t,2);
    assert.equal(JSON.parse(run(a).stdout).sections[0].totalMs,4);
    const result=run(a,b,c);
    assert.equal(result.status,0,result.stderr);
    const report=JSON.parse(result.stdout);
    assert.equal(report.runCount,3);
    assert.equal(report.sections.length,4);
    assert.deepEqual(report.sections[3].gpuMsPerPair,{min:3,median:4,max:6});
    assert.equal(JSON.parse(run(a,b).stdout).sections[0].gpuMsPerPair.median,5);
});

test('rejects duplicates and incompatible profiles',t=>{
    const a=capture(t,3);
    assert.match(run(a,a).stderr,/Duplicate pace/);
    assert.match(run(a,capture(t,4,{depth:20})).stderr,/Incompatible allocation/);
});

test('reports timing failures without dropping the affected tour',t=>{
    const a=capture(t,3);
    for(const options of [{fallback:true},{interval:26000}]){
        const result=run(a,capture(t,4,options));
        assert.equal(result.status,1);
        const report=JSON.parse(result.stdout);
        assert.equal(report.runs[1].fallback,options.fallback?1:0);
        assert.equal(report.sections[0].over25ms,options.interval?300:0);
    }
});
