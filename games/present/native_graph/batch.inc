/* SPDX-License-Identifier: GPL-3.0-or-later */
enum { COMMAND_STRIDE=CMD_WORDS+16 };
struct batch {
    struct ng_words out;
    uint32_t *words;
    volatile uint32_t *done;
    struct ps5_agc_submit_description desc;
    uint64_t start;
};

static struct batch begin_batch(unsigned span)
{
    uint32_t *words=(uint32_t *)command.ptr+span*COMMAND_STRIDE;
    uint32_t *tail=words+CMD_WORDS;
    memset(tail,0,64);
    return (struct batch){.out={words,tail,0},.words=words,.done=tail};
}

static int send_batch(struct batch *batch)
{
    ng_emit_done(&batch->out,(uintptr_t)batch->done,MARKER);
    if (batch->out.overflow) return 0;
    flush(batch->words,(size_t)(batch->out.at-batch->words)*sizeof *batch->words);
    flush((const void *)batch->done,64);
    batch->desc=(struct ps5_agc_submit_description){
        .words=batch->words,.word_count=(uint32_t)(batch->out.at-batch->words)
    };
    batch->start=sceKernelGetProcessTime();
    unsafe_gpu=1;
    return sceAgcDriverSubmitDcb(&batch->desc)==0;
}

static int wait_batch(const struct batch *batch)
{
    if (sceAgcSuspendPoint()) return 0;
    do {
        flush((const void *)batch->done,64);
        if (*batch->done==MARKER) { unsafe_gpu=0; return 1; }
        sceKernelUsleep(25);
    } while (sceKernelGetProcessTime()-batch->start<5000000);
    return 0;
}
