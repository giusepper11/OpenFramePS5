import assert from 'node:assert/strict';
import {summarize} from './summarize_direct.mjs';
const header='seq\tepoch\tpool\tflex_rc\tflex_bytes\talign\trc\tstatus\tblock_bytes\n';
const rows='0\t1\t65536\t0\t1\t0\t-1\terror\t-1\n'+
    '0\t1\t65536\t0\t1\t16384\t0\tok\t0\n'+
    '0\t1\t65536\t0\t1\t65536\t0\tok\t65536\n';
const [a]=summarize(header+rows+'1\t');
assert.equal(a.byAlignment[0].minBytes,null);
assert.equal(a.byAlignment[16384].minBytes,0);
assert.equal(a.byAlignment[65536].maxBytes,65536);
assert.equal(a.gameAvailableBytes,null);
assert.throws(()=>summarize(header+rows.replace('ok\t0','ok\t77777')));
assert.deepEqual(summarize(header+rows.slice(0,-2)),[]);
console.log('Synthetic direct memory checks passed');
