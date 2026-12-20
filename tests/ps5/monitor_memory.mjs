// Local, bounded, read-only ps5-exporter capture. No title or console control.
import {appendFileSync,writeFileSync,existsSync} from 'node:fs';
import {isIPv4} from 'node:net';
import {pathToFileURL} from 'node:url';
import {setTimeout as sleep} from 'node:timers/promises';
import assert from 'node:assert/strict';

export function sample(text) {
    const fields = {poolBytes:null,largestFreeBytes:null,gameRunning:null,titleId:null,
        fps:null,wiredBytes:{},residentBytesByName:{},collectors:{},scrapeSeconds:null};
    const scalar = {ps5_direct_memory_bytes:'poolBytes',
        ps5_direct_memory_largest_free_bytes:'largestFreeBytes',ps5_game_running:'gameRunning',
        ps5_fps:'fps',ps5_exporter_scrape_seconds:'scrapeSeconds'};
    for (const line of text.split(/\r?\n/)) {
        const m = line.match(/^(ps5_\w+)(?:\{(.*)\})?\s+(\S+)\s*$/);
        if (!m) continue;
        const [,key,labels='',raw]=m, value=Number(raw);
        if (!Number.isFinite(value) || value<0) continue;
        const label=k=>labels.match(new RegExp('(?:^|, *)'+k+'="([^"]+)"'))?.[1];
        if (scalar[key]) fields[scalar[key]]=value;
        if (key==='ps5_game_info' && value===1) fields.titleId=label('title_id')??null;
        if (key==='ps5_memory_wired_bytes' && label('vm')) fields.wiredBytes[label('vm')]=value;
        if (key==='ps5_process_resident_bytes' && label('name')) fields.residentBytesByName[label('name')]=value;
        if (key==='ps5_exporter_collector_success' && label('collector')) fields.collectors[label('collector')]=value;
    }
    fields.blockStatus = fields.collectors.direct_memory===0 ? 'failed' :
        fields.largestFreeBytes===null ? 'missing' : !(fields.poolBytes>0) ||
        fields.largestFreeBytes>fields.poolBytes ? 'invalid-pool' : 'observed';
    return fields;
}

async function capture(host,file,seconds) {
    assert(isIPv4(host) && file && Number.isInteger(seconds) && seconds>0 && seconds<=7200);
    writeFileSync(file,'',{flag:'wx'});
    const start=performance.now();
    while (performance.now()-start<seconds*1000 && !existsSync(file+'.stop')) {
        const t=performance.now();
        const row={utc:new Date().toISOString(),elapsedMs:Math.round(t-start),
            source:'ps5-exporter',scope:'external',gameAvailableBytes:null};
        try {
            const res=await fetch('http://'+host+':9100/metrics',
                {redirect:'error',signal:AbortSignal.timeout(6000)});
            if(!res.ok) throw Error('HTTP '+res.status);
            Object.assign(row,sample(await res.text()));
        } catch(e) {
            row.error=e.cause?.code || e.message;
            row.blockStatus='gap';
        }
        row.durationMs=Math.round(performance.now()-t);
        appendFileSync(file,JSON.stringify(row)+'\n');
        await sleep(Math.max(100,1000-row.durationMs));
    }
}

if(process.argv[1] && import.meta.url===pathToFileURL(process.argv[1]).href)
    await capture(process.argv[2],process.argv[3],Number(process.argv[4]));
