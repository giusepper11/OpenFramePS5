/* SPDX-License-Identifier: GPL-3.0-or-later
 * Offline replay after confirmed blank. No readback in the timing window. */
extern int lab_reference74;

static int compare74(display *d)
{
    enum { COLOR_PAIRS=16 };
    static uint64_t reference[LAB_PAIRS+COLOR_PAIRS];
    unsigned different=0;
    for (unsigned scene=0;scene<2;scene++) {
        if (of_agc_enable(1)) return OF_AGC_FAILED;
        uint32_t *mid=pixels73(d,2);
        memset(mid,0,LAB_WORDS*4);
        sync73(mid,LAB_WORDS);
        unsigned count=scene?COLOR_PAIRS:LAB_PAIRS;
        for (unsigned i=0;i<=count;i++) {
            uint32_t *src=pixels73(d,i%2);
            if (!scene) source73(src,i);
            else {
                /* Chromatic edges, checkerboard occlusion and a hard cut. */
                for (unsigned y=0;y<LAB_H;y++) for (unsigned x=0;x<LAB_W;x++) {
                    unsigned u=(x+17*i)&255, v=(y+9*i)&255;
                    unsigned color=u|(v<<8)|((u^v)<<16);
                    if (((x/48+y/48)&1) && x>70*i && x<70*i+320) color=0x20a0f0;
                    if (i>=8) color^=0xffffff;
                    src[display_tile(x,y,LAB_COLS)]=0xff000000u|color;
                }
                sync73(src,LAB_WORDS);
            }
            int rc=of_agc_submit_frame(i%2,i,1);
            if (rc) return rc;
            if (!i) continue;
            rc=of_agc_generate_frame(1);
            if (rc) return rc;
            sync73(mid,LAB_WORDS);
            uint64_t hash=UINT64_C(14695981039346656037);
            for (unsigned j=0;j<LAB_WORDS;j++)
                hash=(hash^mid[j])*UINT64_C(1099511628211);
            unsigned index=(scene?LAB_PAIRS:0)+i-1;
            if (lab_reference74) reference[index]=hash;
            else if (hash!=reference[index]) ++different;
        }
        LOG("74 reference=%d scene=%u pairs=%u mismatches=%u\n",
            lab_reference74,scene,count,different);
    }
    return different?OF_AGC_FAILED:OF_AGC_OK;
}
