// Read a local monitor_memory.mjs trace without exposing other process names.
import {readFileSync} from 'node:fs';
const text=readFileSync(process.argv[2],'utf8');
const rows=text.split('\n').slice(0,-1).map(line=>JSON.parse(line));
const groups=[];
for(const r of rows) {
    const phase=r.gameRunning===0?'menu':r.titleId||'unknown';
    if(groups.at(-1)?.[0]!==phase) groups.push([phase,[]]);
    groups.at(-1)[1].push(r);
}
function stats(values) {
    const mib=values.filter(Number.isFinite).map(n=>n/1048576).sort((a,b)=>a-b);
    const p=f=>mib[Math.floor((mib.length-1)*f)];
    return mib.length ? {count:mib.length,min:p(0),p05:p(.05),median:p(.5),max:p(1)} : null;
}
for (const [phase,list] of groups) {
    const valid=list.filter(r=>r.blockStatus==='observed');
    console.log(JSON.stringify({phase,count:list.length,first:list[0].utc,last:list.at(-1).utc,
        gaps:list.filter(r=>r.blockStatus==='gap').length,
        blockStatus:Object.fromEntries(Object.entries(Object.groupBy(list,r=>r.blockStatus))
            .map(([key,items])=>[key,items.length])),
        externalLargestBlockMiB:stats(valid.map(r=>r.largestFreeBytes)),
        externalPoolMiB:stats(list.map(r=>r.poolBytes)),
        aggregateEbootResidentMiB:stats(list.map(r=>r.residentBytesByName?.['eboot.bin'])),
        gameAvailableBytes:null}));
}
console.log(JSON.stringify({maxSampleIntervalMs:rows.reduce((max,r,i)=>i?
    Math.max(max,r.elapsedMs-rows[i-1].elapsedMs):max,0)}));
