/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "gpu_timestamp.h"
#include <assert.h>

int main(void)
{
    uint32_t words[2*AGC_STAMP_WORDS+1]={0};
    struct ng_words stream={words,words+2*AGC_STAMP_WORDS,0};
    const uint64_t address=UINT64_C(0x2244008008);
    for (unsigned i=0;i<2;i++) agc_emit_timestamp(&stream,address+i*sizeof(uint64_t));
    assert(!stream.overflow && stream.at==stream.end);
    for (unsigned i=0;i<2;i++) {
        const uint32_t *stamp=words+i*AGC_STAMP_WORDS;
        assert(stamp[0]==0xc0064900 && stamp[1]==0x0030c528 && stamp[2]==0x63000000);
        assert(stamp[3]==(uint32_t)(address+i*sizeof(uint64_t)) && stamp[4]==address>>32);
        assert(!stamp[5] && !stamp[6] && !stamp[7]);
    }
    agc_emit_timestamp(&stream,address);
    assert(stream.overflow && !words[2*AGC_STAMP_WORDS]);
    assert(agc_timestamp_delta(10000,11000)==1000);
    assert(!agc_timestamp_delta(0,11000));
    assert(!agc_timestamp_delta(10000,0));
    assert(!agc_timestamp_delta(10001,10000));
    assert(!agc_timestamp_delta(10000,10000));
    assert(!agc_timestamp_delta(1,UINT64_MAX));
}
