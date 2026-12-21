#define VK_NO_PROTOTYPES
#include "provider.h"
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

static int run(int app,x2_provider *p,x2_owner *o)
{
    if (!p->context || !p->context->device || !p->resolve || !p->acquire ||
        !p->submit_and_wait || !p->present_and_wait || !p->drain || !p->close) return 0;
    o->device=p->context->device;
    if (ngp_open(p->context,p->resolve)) return 0;
    while (o->pairs<120 && target(app)) {
        x2_pair pair={0};
        int result=p->acquire(p->user,&pair);
        if (!result) return o->pairs!=0;
        if (result!=1 || !target(app) ||
            !x2_record(o,pair.cmd,&pair.a,&pair.b,pair.device,pair.mid) ||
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

int main(void)
{
    int app=sceSystemServiceGetAppIdOfRunningBigApp();
    x2_provider p={0};
    x2_owner o={0};
    if (!target(app)) {
        puts("lab=34 target=unmatched pairs=0");
        return 1;
    }
    if (lab34_connect(app,&p)!=1) {
        puts("lab=34 target=PPSA01547 provider=none reason=no-final-surface pairs=0");
        return 2;
    }
    int ok=run(app,&p,&o);
    if (!p.drain || !p.drain(p.user)) {
        puts("lab=34 error=unresolved-owner-leases");
        return 3;
    }
    ngp_close();
    if (p.close) p.close(p.user);
    printf("lab=34 target=PPSA01547 flow=33 requested_factor=2 pairs=%llu complete=%d\n",
           (unsigned long long)o.pairs,ok);
    return ok?0:4;
}
