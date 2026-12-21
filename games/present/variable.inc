/* Called before summary sorts the phase timing arrays. */
static void rate_summary(const metrics *m,const producer *p)
{
    for (unsigned window=0;window<RATE_WINDOWS;window++) {
        unsigned base=window*RATE_PAIRS,histogram[5]={0},duration=0,spaced=0;
        unsigned streak=0,recovery=0;
        uint32_t real[RATE_PAIRS],mid[RATE_PAIRS];
        unsigned count=phases[phase].pairs<RATE_PAIRS?phases[phase].pairs:RATE_PAIRS;
        for (unsigned j=0;j<count;j++) {
            unsigned k=base+j;
            real[j]=m->age[k]+p->render[k+1];
            mid[j]=m->source[k]+p->render[k+1];
            unsigned a=m->interval[2*k],b=m->interval[2*k+1];
            duration+=a+b;
            ++histogram[rate_ticks(a)];
            ++histogram[rate_ticks(b)];
            if (phase && k && rate_space(p->produced[k],p->produced[k+1])) ++spaced;
            streak=a<=25025 && b<=25025?streak+1:0;
            if (!recovery && streak==10) recovery=j+2-streak;
        }
        /* Internal gaps omit the transition. */
        uint64_t span=p->produced[base+count]-p->produced[base+1];
        LOG("rate phase=%u window=%u target=%u duration=%u span=%llu one=%u two=%u three=%u longer=%u spaced=%u recovery=%u first=%u endpoint=%u\n",
            phase,window,rate_target(base+1),duration,(unsigned long long)span,
            histogram[1],histogram[2],histogram[3],histogram[4],spaced,recovery,
            lab_percentile(mid,count,95),lab_percentile(real,count,95));
    }
}
