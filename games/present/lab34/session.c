#define VK_NO_PROTOTYPES
#include "stream.h"
#include "hud.h"
#include <string.h>

extern int sceSystemServiceGetAppIdOfRunningBigApp(void);
extern int sceSystemServiceGetAppTitleId(int,char *);

int lab34_target(int app)
{
    char title[64]={0};
    return app>0 && app==sceSystemServiceGetAppIdOfRunningBigApp() &&
           !sceSystemServiceGetAppTitleId(app,title) &&
           !memcmp(title,"PPSA01547",sizeof "PPSA01547");
}

static int run(int app,x2_provider *p,x2_stream *stream,x2_owner *o,struct radv_pass *hud)
{
    if (!p->context || !p->context->device || !p->resolve ||
        (stream?(!stream->next || !stream->retire):!p->acquire) ||
        !p->submit_and_wait || !p->present_and_wait || !p->drain || !p->close) return 0;
    o->device=p->context->device;
    if (!lab34_target(app) || ngp_open(p->context,p->resolve)) return 0;
    x2_frame previous={0};
    if (stream && (stream->next(p->user,&previous)!=1 ||
                   !ngp_usable(&previous.color,o->device))) return 0;
    while (o->pairs<LAB34_MAX_PAIRS && lab34_target(app)) {
        x2_pair pair={0};
        int result;
        if (stream) {
            x2_frame next={0};
            result=stream->next(p->user,&next);
            pair=(x2_pair){previous.color,next.color,next.cmd,o->device,next.mid,next.fixed_hud};
        } else result=p->acquire(p->user,&pair);
        if (!result) return o->pairs!=0 && lab34_target(app);
        if (result!=1 || !lab34_target(app) || !valid_hud(&pair) ||
            !x2_record(o,pair.cmd,&pair.a,&pair.b,pair.device,pair.mid) ||
            !record_hud(p,hud,&pair) ||
            p->submit_and_wait(p->user,&pair)!=1 || !x2_completed(o)) return 0;
        const int kinds[]={MID,REAL};
        for (unsigned i=0;i<2;i++) {
            if (!lab34_target(app)) return 0;
            uint64_t tag=p->present_and_wait(p->user,&pair,kinds[i]);
            if (!x2_displayed(o,pair.b.session,pair.b.sequence,kinds[i],tag)) return 0;
        }
        if (stream) {
            stream->retire(p->user,pair.a.session,pair.a.sequence);
            previous.color=pair.b;
        }
    }
    return o->pairs==LAB34_MAX_PAIRS && lab34_target(app);
}

int lab34_session(int app,x2_provider *p,x2_stream *stream,unsigned *pairs)
{
    x2_owner o={0};
    struct radv_pass hud={0};
    int ok=run(app,p,stream,&o,&hud);
    *pairs=(unsigned)o.pairs;
    if (!p->drain || p->drain(p->user)!=1) return LAB34_UNDRAINED;
    if (hud.pipeline) radv_retire(p->context,&hud);
    ngp_close();
    if (p->close) p->close(p->user);
    return ok?0:LAB34_FAILED;
}
