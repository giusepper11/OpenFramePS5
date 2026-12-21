#include "surface.h"
#include <stdio.h>
#ifdef LAB_HOST
#include <time.h>
static void pause43(void) { struct timespec t={0,10000000}; nanosleep(&t,NULL); }
#else
extern int sceKernelUsleep(unsigned);
static void pause43(void) { sceKernelUsleep(10000); }
#endif
extern int sceSystemServiceGetAppIdOfRunningBigApp(void);
extern int lab34_target(int);

static int loopback(int app)
{
    of43_stream tx={0},rx={0};
    int rc=-1;
    if (of43_create(&tx,app,1,1)!=OF43_OK) return rc;
    rc=-2;
    if (of43_open(&rx,app,1)!=OF43_OK) goto end;
    for (unsigned n=0;n<2;n++) {
        uint32_t *dst;
        const uint32_t *src;
        rc=-3;
        if (of43_begin(&tx,n,&dst)!=OF43_OK) goto end;
        for (unsigned j=0;j<OF43_BYTES/4;j++) dst[j]=0xff000000u|(j^(n<<22));
        if (of43_commit(&tx)!=OF43_OK || of43_take(&rx,&src)!=OF43_OK ||
            of43_begin(&tx,n+1,&dst)!=OF43_WAIT) goto end;
        rc=-4;
        for (unsigned j=0;j<OF43_BYTES/4;j++)
            if (src[j]!=(0xff000000u|(j^(n<<22)))) goto end;
        if (of43_retire(&rx)!=OF43_OK || !of43_idle(&tx)) goto end;
    }
    rc=2;
end:
    if (rx.page && of43_close(&rx)!=OF43_OK) rc=-5;
    if (of43_close(&tx)!=OF43_OK) rc=-5;
    return rc;
}

int main(void)
{
    int app=sceSystemServiceGetAppIdOfRunningBigApp();
    if (!lab34_target(app)) return 1;
    int check=loopback(app);
    of43_stream source={0};
    unsigned attempts=0,received=0;
    int rc=OF43_WAIT;
    while (attempts<501 && received<2 && lab34_target(app)) {
        ++attempts;
        if (!source.page) rc=of43_open(&source,app,0);
        if (source.page) {
            const uint32_t *pixels;
            rc=of43_take(&source,&pixels);
            if (rc==OF43_OK) {
                /* Touch the full lease without retaining any game pixels. */
                volatile uint32_t sample=0;
                for (unsigned i=0;i<OF43_BYTES/4;i++) sample^=pixels[i];
                (void)sample;
                rc=of43_retire(&source);
                if (rc==OF43_OK) ++received;
            }
        }
        if (rc<0) break;
        if (attempts<501 && received<2) pause43();
    }
    int offered=source.page!=NULL;
    if (offered && of43_close(&source)!=OF43_OK) rc=OF43_IO;
    int status=!lab34_target(app)?1:rc<0?3:received==2?0:2;
    const char *reason=status==1?"changed":rc==OF43_IO?"transport-error":rc<0?"invalid":
        received==2?"received":offered?"incomplete":"no-offer";
    char message[192];
    snprintf(message,sizeof message,
        "lab=43 target=PPSA01547 synthetic=%d attempts=%u offered=%d frames=%u generated=0 reason=%s exit=%d",
        check,attempts,offered,received,reason,status);
    puts(message);
#ifndef LAB_HOST
    FILE *file=fopen("/data/openframe/lab43-status.txt","w");
    if (file) { fprintf(file,"%s\n",message); fclose(file); }
#endif
    return status;
}
