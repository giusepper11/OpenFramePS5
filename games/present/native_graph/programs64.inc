/* SPDX-License-Identifier: GPL-3.0-or-later */
enum { SCENE64, IN64, OUT64, REAL64, SUMMARY64, COUNT64 };
static const struct program shaders[]={
    SHADER(scene63),SHADER(in2160),SHADER(out2160),SHADER(real),SHADER(summary)
};
static uint32_t *report64;

static int load_programs64(void)
{
    for (unsigned i=0;i<COUNT64;i++) {
        const struct program *p=shaders+i;
        const struct ngs_header *s=p->data;
        unsigned count64=i==SUMMARY64?4:2;
        unsigned sampled=0;
#ifdef LAB_TILED71
        sampled=i==SUMMARY64?2:i==OUT64;
#endif
        if (ng_shader_check(p->data,p->bytes) || s->binding_count!=count64 ||
            s->table_bytes!=16*count64+32*sampled || s->code_bytes>CODE_SLOT) return __LINE__;
        for (unsigned j=0;j<count64;j++) {
            const struct ngs_binding *b=ng_shader_binding(s,j);
            if (!b || b->type!=(j<sampled?NGS_SAMPLED_IMAGE:NGS_STORAGE_BUFFER) ||
                b->offset!=16*j+32*(j<sampled?j:sampled)) return __LINE__;
        }
        memcpy(programs+i*CODE_SLOT,(const uint8_t *)s+s->header_bytes,s->code_bytes);
    }
    flush(programs,COUNT64*CODE_SLOT);
    report64=(uint32_t *)(programs+7*CODE_SLOT+640);
    return 0;
}

static int dispatch64(struct ng_words *out,unsigned index,unsigned slot,
                      const struct ng_image *const views[],unsigned count)
{
    if (index>=COUNT64 || slot>=4) return 0;
    const struct ngs_header *shader=shaders[index].data;
    uint32_t *table=(uint32_t *)(programs+7*CODE_SLOT+slot*128);
    if (count!=shader->binding_count) return 0;
    for (unsigned i=0;i<count;i++) {
        if (!views[i]->address || !views[i]->bytes || views[i]->bytes>UINT32_MAX) return 0;
        const struct ngs_binding *binding=ng_shader_binding(shader,i);
        uint32_t *dst=table+binding->offset/4;
        if (binding->type==NGS_SAMPLED_IMAGE) ng_desc_sampled_image(dst,views[i],NG_NEAREST);
        else ng_desc_storage_buffer(dst,views[i]->address,(uint32_t)views[i]->bytes);
    }
    flush(table,shader->table_bytes);
    return !ng_emit_dispatch(out,shader,(uintptr_t)(programs+index*CODE_SLOT),(uintptr_t)table,
                             index==SUMMARY64?1:480,index==SUMMARY64?1:270);
}

static int record_conversion(enum native_convert55_kind kind,const struct ng_image *src,
                             const struct ng_image *dst,unsigned slot,struct ng_words *out)
{
    const struct ng_image *views[]={src,dst};
    unsigned index=kind==NATIVE_CONVERT55_IN?IN64:kind==NATIVE_CONVERT55_OUT?OUT64:REAL64;
    return dispatch64(out,index,slot,views,2);
}

static int summary64(struct ng_words *out,volatile uint32_t *done,const struct ng_image *a,
                     const struct ng_image *b,const struct ng_image *dst)
{
    const struct ng_image result={.address=(uintptr_t)report64,.bytes=12};
    const struct ng_image *views[]={a,b,dst,&result};
    ng_emit_barrier(out,(uintptr_t)(done+7),1);
    return dispatch64(out,SUMMARY64,3,views,4);
}
