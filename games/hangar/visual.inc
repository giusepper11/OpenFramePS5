/* Linear BGRA8, no HUD. Replay after the final flip has retired. */
static FILE *hg_file;

static int hg_open(void)
{
    const char *path="/data/OpenFrame-Hangar-visual" PROFILE_SET ".bgra";
    FILE *old=fopen(path,"rb");
    if (old) { fclose(old); return 0; }
    if (errno!=ENOENT) return 0;
    hg_file=fopen(path,"wb");
    return hg_file!=NULL;
}

static int hg_region(const uint32_t *src,unsigned x,unsigned y,unsigned w,unsigned h)
{
    static uint32_t block[SP_OUT_W*16];
    if (!src || x+w>SP_OUT_W || y+h>SP_OUT_H || h%16) return 0;
    for (unsigned j=0;j<h;j+=16) {
        for (unsigned k=0;k<16;k++)
            for (unsigned i=0;i<w;i++)
                block[k*w+i]=src[sp_tile_index(x+i,y+j+k)];
        if (fwrite(block,sizeof *block,16*w,hg_file)!=16*w) return 0;
    }
    return 1;
}

static int hg_capture(unsigned mode,unsigned step,const uint32_t *mid,const uint32_t *real)
{
    const uint32_t *pair[]={mid,real};
    if (mode==3 && step>=164) {
        static const unsigned origins[][2]={{2820,600},{1360,940},{1312,1640},{2112,1520}};
        for (unsigned k=0;k<2;k++)
            for (unsigned r=0;r<4;r++)
                if (!hg_region(pair[k],origins[r][0],origins[r][1],512,320)) return 0;
    }
    if (step==180)
        for (unsigned k=0;k<2;k++)
            if (!hg_region(pair[k],0,0,SP_OUT_W,SP_OUT_H)) return 0;
    return 1;
}
