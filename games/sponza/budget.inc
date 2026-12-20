/* Shared by the two PS5 viewers. Trials precede the measured session. */
#include "budget.h"
static FILE *budget_log;
static uint64_t next_budget;

static void budget_record(const char *stage,const sp_effects *e,const sp_trial *t)
{
    if (!budget_log) return;
    uint64_t now=sceKernelGetProcessTime();
    struct radv_budget_sample s=radv_budget_read(sceKernelGetDirectMemorySize(),
        PS5_KERNEL_DIRECT_ALIGNMENT,sceKernelAvailableDirectMemorySize,
        sceKernelAvailableFlexibleMemorySize);
    const char *status=!s.queried?"no-pool":s.direct_rc?"error":s.largest<0?"invalid":"ok";
    uint64_t limit=t?t->limit:0;
#ifdef SP_COMPACT
    if (e) limit=256ull<<20;
#endif
    char row[384];
    int n=snprintf(row,sizeof row,"%llu\t%s\t%lld\t%u\t%s\t%d\t%lld\t%d\t%lld\t%llu\t%llu\t%llu\t%llu\t%u\n",
        (unsigned long long)now,stage,(long long)s.pool,(unsigned)PS5_KERNEL_DIRECT_ALIGNMENT,
        status,(int)s.direct_rc,(long long)s.largest,(int)s.flexible_rc,(long long)s.flexible,
        (unsigned long long)limit,(unsigned long long)(t?t->remaining:sp_effects_live(e)),
        (unsigned long long)(t?t->peak:sp_effects_peak(e)),(unsigned long long)(t?t->denied:0),
        t?t->handles:0);
    if (n<=0 || (size_t)n>=sizeof row ||
        fwrite(row,1,(size_t)n,budget_log)!=(size_t)n || fflush(budget_log)) {
        LOG("budget write failed\n");
        fclose(budget_log);
        budget_log=NULL;
    }
}

static int budget_open(void)
{
#ifdef SP_HANGAR
    const char *game="Hangar";
#else
    const char *game="Sponza";
#endif
    char path[96];
    for (unsigned i=1;i<=999;i++) {
#ifdef SP_COMPACT
        snprintf(path,sizeof path,"/data/OpenFrame-%s-compact-%03u.tsv",game,i);
#else
        snprintf(path,sizeof path,"/data/OpenFrame-%s-budget-%03u.tsv",game,i);
#endif
        FILE *old=fopen(path,"rb");
        if (old) { fclose(old); continue; }
        if (errno!=ENOENT || !(budget_log=fopen(path,"wb"))) break;
        LOG("budget trace %s\n",path);
        static const char header[]="us\tstage\tpool\talignment\tstatus\tdirect_rc\tlargest\tflex_rc\tflexible\tlimit\tlive\tpeak\tdenied\ttrial_handles\n";
        if (fwrite(header,1,sizeof header-1,budget_log)!=sizeof header-1) {
            fclose(budget_log);
            budget_log=NULL;
            break;
        }
        budget_record("startup",NULL,NULL);
        return budget_log!=NULL;
    }
    LOG("budget trace unavailable\n");
    return 0;
}

static int budget_trials(const of_fsr_radv_device *device)
{
    budget_record("before-effects",NULL,NULL);
    for (unsigned mib=32;mib<=256;mib*=2) {
        sp_trial t;
        int fit=sp_budget_trial(device,(uint64_t)mib<<20,&t);
#ifdef SP_EMBEDDED
        budget_record(fit<0?"failure":fit?"planned-fit":"planned-reject",NULL,&t);
#else
        budget_record(fit<0?"failure":fit?"constructed":"rejected",NULL,&t);
#endif
        if (fit<0 || !budget_log) return 0;
    }
    return 1;
}

static void budget_frame(const sp_effects *e)
{
    uint64_t now=sceKernelGetProcessTime();
    if (now<next_budget) return;
    budget_record("playback",e,NULL);
    next_budget=now+1000000;
}

static void budget_close(void)
{
    budget_record("teardown",NULL,NULL);
    if (budget_log) fclose(budget_log);
}
