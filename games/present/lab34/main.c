#define VK_NO_PROTOTYPES
#include "hud.h"
#include <stdio.h>
#include <string.h>

extern int sceSystemServiceGetAppIdOfRunningBigApp(void);
extern int sceSystemServiceGetAppTitleId(int,char *);

static int target(int app)
{
    char title[64]={0};
    return app>0 && app==sceSystemServiceGetAppIdOfRunningBigApp() &&
           !sceSystemServiceGetAppTitleId(app,title) &&
           !memcmp(title,"PPSA01547",sizeof "PPSA01547");
}

static int run(int app,x2_provider *p,x2_owner *o,struct radv_pass *hud)
{
    if (!p->context || !p->context->device || !p->resolve || !p->acquire ||
        !p->submit_and_wait || !p->present_and_wait || !p->drain || !p->close) return 0;
    o->device=p->context->device;
    if (ngp_open(p->context,p->resolve)) return 0;
    while (o->pairs<120 && target(app)) {
        x2_pair pair={0};
        int result=p->acquire(p->user,&pair);
        if (!result) return o->pairs!=0;
        if (result!=1 || !target(app) || !valid_hud(&pair) ||
            !x2_record(o,pair.cmd,&pair.a,&pair.b,pair.device,pair.mid) ||
            !record_hud(p,hud,&pair) ||
            !p->submit_and_wait(p->user,&pair) || !x2_completed(o)) return 0;
        const int kinds[]={MID,REAL};
        for (unsigned i=0;i<2;i++) {
            if (!target(app)) return 0;
            uint64_t tag=p->present_and_wait(p->user,&pair,kinds[i]);
            if (!x2_displayed(o,pair.b.session,pair.b.sequence,kinds[i],tag)) return 0;
        }
    }
    return o->pairs==120;
}

static int report(int code,const char *message)
{
    puts(message);
#ifndef LAB_HOST
    /* A launcher may not forward stdout. Publish only the lab outcome. */
    FILE *file=fopen("/data/openframe/lab34-status.txt","w");
    if (file) {
        fprintf(file,"%s exit=%d\n",message,code);
        fclose(file);
    }
#endif
    return code;
}

int main(void)
{
    int app=sceSystemServiceGetAppIdOfRunningBigApp();
    x2_provider p={0};
    x2_owner o={0};
    struct radv_pass hud={0};
    if (!target(app)) {
        return report(1,"lab=34 target=unmatched pairs=0");
    }
    if (lab34_connect(app,&p)!=1) {
        if (!target(app)) return report(1,"lab=34 target=changed pairs=0");
        return report(2,"lab=34 target=PPSA01547 provider=none reason=no-final-surface pairs=0");
    }
    int ok=run(app,&p,&o,&hud);
    if (!p.drain || !p.drain(p.user)) {
        return report(3,"lab=34 error=unresolved-owner-leases");
    }
    if (hud.pipeline) radv_retire(p.context,&hud);
    ngp_close();
    if (p.close) p.close(p.user);
    char message[128];
    snprintf(message,sizeof message,"lab=34 target=PPSA01547 flow=33 requested_factor=2 pairs=%llu complete=%d",
             (unsigned long long)o.pairs,ok);
    return report(ok?0:4,message);
}
