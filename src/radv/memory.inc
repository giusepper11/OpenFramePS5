/* Included by effects.c only in the local profiling build. A non-reset
 * frame resolves history slots before rotation. VkDeviceMemory identities
 * are private and never serialized. */
static void sp_memory_reset(of_compact *e)
{
    e->context.observe_bind=NULL;
    memset(&e->memory,0,sizeof e->memory);
}

static void mem_add(struct sp_memory *m,const struct radv_resource *r,
                    const char *group,const char *name)
{
    if (!r->allocation_bytes) return;
    if (!r->memory || m->count>=MEM_SLOTS || !name) { m->failed=1; return; }
    for (unsigned i=0;i<m->count;i++)
        if (m->items[i].memory==r->memory) { m->failed=1; return; }
    struct mem_item *a=&m->items[m->count++];
    a->group=group;
    snprintf(a->name,sizeof a->name,"%s",name);
    a->memory=r->memory;
    a->bytes=r->allocation_bytes;
    m->live+=a->bytes;
}

static void mem_use(of_compact *e,struct mem_step *s,const struct radv_resource *r)
{
    if (!r->memory && r->view) {
        /* Only owned pyramids count. Inputs borrowed from the game do not. */
        for (unsigned i=MIP0;i<=MIP5;i++)
            if (e->temporal.slots[i].view==r->view) r=e->temporal.slots+PYRAMID;
        for (unsigned i=FG_GAME_LEVEL;i<FG_COUNTERS;i++)
            if (e->generation.slots[i].view==r->view)
                r=e->generation.slots+(i<FG_COLOR_LEVEL?FG_GAME:FG_COLOR);
    }
    if (!r->allocation_bytes) return;
    struct sp_memory *m=&e->memory;
    for (unsigned i=0;i<m->count;i++) {
        if (r->memory!=m->items[i].memory) continue;
        if (!s->used[i]) {
            s->used[i]=1;
            m->items[i].uses++;
        }
        return;
    }
    m->failed=1;
}

static struct mem_step *mem_new(struct sp_memory *m,const char *name,unsigned level)
{
    if (m->steps_used>=MEM_STEPS) { m->failed=1; return NULL; }
    struct mem_step *s=&m->steps[m->steps_used++];
    s->name=name;
    s->level=level;
    return s;
}

/* Some stages bind all descriptor sets before the first dispatch.
 * Record these in binding order and label them at dispatch time. */
static void mem_bind(void *user,const char *name,const struct radv_resource *r,uint32_t count)
{
    of_compact *e=user;
    struct mem_step *s=mem_new(&e->memory,name,UINT32_MAX);
    if (s) for (unsigned i=0;i<count;i++) mem_use(e,s,r+i);
}

static void sp_memory_begin(of_compact *e,int reset)
{
    struct sp_memory *m=&e->memory;
    e->context.observe_bind=NULL;
    m->active=0;
    if (reset || m->count) return;
    m->active=1;
    e->context.bind_user=e;
    e->context.observe_bind=mem_bind;
    static const char *const temporal[SLOT_COUNT]={
        "COLOR","DEPTH","MOTION","REACTIVE","COMPOSITION","EXPOSURE",
        "DILATED_MOTION","DILATED_DEPTH","RECONSTRUCTED","FAR_DEPTH","FAR_HALF",
        "ATOMIC_LUMA","ATOMIC_CHANGE","LUMA_LAST","PYRAMID","SHADING","MASKS","LOCKS",
        "INSTABILITY","OUTPUT","FRAME_INFO","LUMA","OLD_LUMA","ACCUM","OLD_ACCUM",
        "HISTORY","OLD_HISTORY","INTERNAL","OLD_INTERNAL",
        [CONSTANTS]="CONSTANTS",[SPD]="SPD"};
    static const char *const fg[FG_CURRENT]={
        "PREVIOUS","DEPTH","MOTION","LAST_DEPTH","MID_DEPTH","Z","MV","DISTORT",
        "DISOCCLUSION","X","Y","OX","OY","RESULT","MASK","GAME","COLOR",
        [FG_COUNTERS]="COUNTERS",[FG_CB]="CB",[FG_SMALL]="SMALL",[FG_LARGE]="LARGE"};
    static const char *const flow[]={"COLOR","HIST","PREV_HIST","TEMP","SCD",
                                     "LUMA","PREV","RAW","FILTERED","CB"};
    for (unsigned i=0;i<SLOT_COUNT;i++) {
        if (i==OUTPUT && e->temporal.borrowed_output) continue;
        mem_add(m,e->temporal.slots+i,"fsr",temporal[i]);
    }
    for (unsigned i=0;i<FG_CURRENT;i++) {
        char key[32];
        if (i>=FG_GAME_LEVEL && i<FG_COUNTERS)
            snprintf(key,sizeof key,"%s_LEVEL_%u",i<FG_COLOR_LEVEL?"GAME":"COLOR",
                     (i-FG_GAME_LEVEL)%12);
        mem_add(m,e->generation.slots+i,"fg",i>=FG_GAME_LEVEL && i<FG_COUNTERS?key:fg[i]);
    }
    for (unsigned i=0;i<OF_COUNT;i++) {
        char key[32];
        if (i>=OF_LUMA)
            snprintf(key,sizeof key,"%s_%u",flow[OF_LUMA+(i-OF_LUMA)/FLOW_LEVELS],
                     (i-OF_LUMA)%FLOW_LEVELS);
        mem_add(m,e->generation.flow.resources+i,"flow",i>=OF_LUMA?key:flow[i]);
    }
    mem_add(m,&e->layers.old_depth,"layers","OLD_DEPTH");
    mem_add(m,&e->layers.near_map,"layers","NEAR_MAP");
    mem_add(m,&e->layers.far_map,"layers","FAR_MAP");
#ifdef SP_COMPACT_STABLE
    mem_add(m,&e->filter.depth,"compact","OLD_DEPTH");
    mem_add(m,&e->filter.params,"compact","PARAMS");
#endif
    mem_add(m,&e->scanout.hud,"present","HUD");
    mem_add(m,&e->rcas_config,"rcas","CONFIG");
    mem_add(m,&e->encoded,"readback","ENCODED");
    mem_add(m,&e->staging,"readback","STAGING");
    for (unsigned i=0;i<RADV_PRESENT_SLOTS;i++)
        if (e->scanout.buffers[i].memory) m->imported+=RADV_PRESENT_STRIDE;
    if (m->live!=e->context.allocated) m->failed=1;
    m->peak=e->context.peak;
}

static void sp_memory_pass(of_compact *e,const char *name,unsigned level)
{
    struct sp_memory *m=&e->memory;
    if (!m->active) return;
    const char *shader=!strncmp(name,"present.",8)?"present":name;
    for (unsigned i=0;i<m->steps_used;i++) {
        struct mem_step *s=m->steps+i;
        if (s->level==UINT32_MAX && !strcmp(s->name,shader)) {
            s->name=name;
            s->level=level;
            return;
        }
    }
    /* Transfers and clear/update intervals have no descriptor set.
     * Match the non-reset command ranges in the record functions. */
    struct mem_step *s=mem_new(m,name,level);
    if (!s) return;
    struct radv_resource *t=e->temporal.slots;
    struct radv_resource *g=e->generation.slots;
    struct radv_resource *f=e->generation.flow.resources;
    if (!strcmp(name,"fsr.inputs")) {
        for (unsigned i=COLOR;i<=COMPOSITION;i++) mem_use(e,s,t+i);
    } else if (!strcmp(name,"fsr.prepare")) {
        mem_use(e,s,t+CONSTANTS);
        mem_use(e,s,t+SPD);
        for (unsigned i=EXPOSURE;i<FRAME_INFO;i++) mem_use(e,s,t+i);
        for (unsigned i=LUMA;i<=INTERNAL;i+=2) mem_use(e,s,t+i);
    } else if (!strcmp(name,"fg.inputs")) {
        mem_use(e,s,g+FG_DEPTH);
        mem_use(e,s,g+FG_MOTION);
    } else if (!strcmp(name,"fg.prepare")) {
        for (unsigned i=FG_LAST_DEPTH;i<FG_COUNTERS;i++)
            if (g[i].image && fg_needs_clear(i)) mem_use(e,s,g+i);
        for (unsigned i=FG_CB;i<=FG_LARGE;i++) mem_use(e,s,g+i);
    } else if (!strcmp(name,"flow.prepare")) {
        for (unsigned i=OF_HIST;i<OF_COUNT;i++)
            if (i!=OF_PREV_HIST && i!=OF_SCD && i!=OF_LUMA && !(i>=OF_PREV && i<OF_RAW))
                mem_use(e,s,f+i);
    } else if (!strcmp(name,"layers.prepare")) {
        mem_use(e,s,&e->layers.near_map);
        mem_use(e,s,&e->layers.far_map);
    } else if (!strcmp(name,"fsr.copy") || !strcmp(name,"bypass")) {
        if (!strcmp(name,"fsr.copy")) mem_use(e,s,t+OUTPUT);
        mem_use(e,s,f+OF_COLOR);
    } else if (!strncmp(name,"readback.",9)) {
        mem_use(e,s,&e->encoded);
        mem_use(e,s,&e->staging);
        mem_use(e,s,!strcmp(name,"readback.mid")?g+FG_RESULT:f+OF_COLOR);
    } else m->failed=1;
}

static int sp_memory_dump(of_compact *e,FILE *file)
{
    char token[256];
    e->context.observe_bind=NULL;
    struct sp_memory *m=&e->memory;
    if (!m->count || !m->steps_used || m->failed || m->peak<m->live) return 0;
    if (profile_write(file,"mem_total\t%llu\t%llu\t%llu\n",(unsigned long long)m->live,
        (unsigned long long)m->peak,(unsigned long long)m->imported)<0) return 0;
    for (unsigned i=0;i<m->count;i++) {
        const struct mem_item *a=m->items+i;
        if (profile_write(file,"mem_resource\t%s\t%s\t%llu\t%u\n",a->group,a->name,
                    (unsigned long long)a->bytes,a->uses)<0) return 0;
    }
    for (unsigned j=0;j<m->steps_used;j++) {
        const struct mem_step *s=m->steps+j;
        if (s->level==UINT32_MAX) return 0;
        VkDeviceSize bytes=0,shared=0;
        for (unsigned i=0;i<m->count;i++) if (s->used[i]) {
            bytes+=m->items[i].bytes;
            if (m->items[i].uses>1) shared+=m->items[i].bytes;
        }
        if (profile_write(file,"mem_pass\t%s\t%u\t%llu\t%llu\t",s->name,s->level,
                    (unsigned long long)bytes,(unsigned long long)shared)<0) return 0;
        const char *separator="";
        for (unsigned i=0;i<m->count;i++) if (s->used[i]) {
            const struct mem_item *a=m->items+i;
            if (profile_write(file,"%s%s.%s",separator,a->group,a->name)<0) return 0;
            separator=",";
        }
        if (profile_write(file,"\n")<0) return 0;
    }
    return 1;
}
