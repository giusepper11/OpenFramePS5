// A live transfer may end part way through the last row or triplet.
import {readFileSync} from 'node:fs';
import assert from 'node:assert/strict';
import {pathToFileURL} from 'node:url';

export function summarize(text) {
    const rows=text.split('\n').slice(0,-1).map(l=>l.trimEnd().split('\t'));
    assert.equal(rows.shift()?.join(' '),'seq epoch pool flex_rc flex_bytes align rc status block_bytes');
    const phases=[];
    const align=[0,16384,65536];
    for(let i=0;i+2<rows.length;i+=3){
        const group=rows.slice(i,i+3);
        const [seq,epoch,pool]=group[0].map(Number);
        assert(seq===i/3 && Number.isSafeInteger(epoch) && Number.isSafeInteger(pool));
        let phase=phases.at(-1);
        if(!phase || phase.poolBytes!==pool){
            phase={poolBytes:pool,firstEpoch:epoch,samples:0,byAlignment:{},gameAvailableBytes:null};
            phases.push(phase);
        }
        phase.samples++;
        phase.lastEpoch=epoch;
        for(const [j,row] of group.entries()){
            assert.equal(row.length,9);
            assert.deepEqual(row.slice(0,5),group[0].slice(0,5));
            const [, , , , ,a,rc,status,b]=row, bytes=Number(b);
            assert.equal(Number(a),align[j]);
            const s=phase.byAlignment[a]??={counts:{},minBytes:null,maxBytes:null};
            if(status==='ok'){
                assert(rc==='0' && pool>0 && Number.isSafeInteger(bytes) && bytes>=0 && bytes<=pool);
                s.minBytes=Math.min(s.minBytes??bytes,bytes);
                s.maxBytes=Math.max(s.maxBytes??bytes,bytes);
            } else {
                assert(bytes===-1);
                assert((status==='no-pool' && pool<=0 && rc==='NA') ||
                    (pool>0 && status==='error' && Number.isInteger(Number(rc)) && Number(rc)!==0) ||
                    (pool>0 && status==='invalid' && rc==='0'));
            }
            const key=status==='error'?'error 0x'+(Number(rc)>>>0).toString(16):status;
            s.counts[key]=(s.counts[key]??0)+1;
        }
    }
    return phases;
}
if(process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href)
    console.log(JSON.stringify(summarize(readFileSync(process.argv[2],'utf8')),null,2));
