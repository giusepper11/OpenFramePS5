/* In-process host trials with a real Vulkan device and the UHD inventory. */
static int check_budgets(const of_fsr_radv_device *device)
{
    sp_trial t;
    if (sp_budget_trial(device,0,&t)!=-1) return 0;
    for (unsigned mib=32;mib<=256;mib*=2) {
        int status=sp_budget_trial(device,(uint64_t)mib<<20,&t);
        fprintf(stderr,"limit=%u MiB status=%d peak=%llu denied=%llu remaining=%llu handles=%u\n",
            mib,status,(unsigned long long)t.peak,(unsigned long long)t.denied,
            (unsigned long long)t.remaining,t.handles);
        if (status!=0 || t.peak>t.limit || t.denied<=t.limit-t.peak ||
            t.remaining || t.handles) return 0;
    }
    /* A larger control must succeed, then an exact fit and one byte less. */
    if (sp_budget_trial(device,UINT64_MAX,&t)!=1 || !t.peak) return 0;
    uint64_t peak=t.peak;
    return sp_budget_trial(device,peak,&t)==1 && t.peak==peak &&
           sp_budget_trial(device,peak-1,&t)==0;
}
