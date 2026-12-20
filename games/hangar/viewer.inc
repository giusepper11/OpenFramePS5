#ifndef SP_PROFILE
int save_image(const char *,const uint32_t *);

static int capture_pair(unsigned profile,const uint32_t *real,const uint32_t *mid)
{
    char name[96];
    for (unsigned k=0;k<2;k++) {
        snprintf(name,sizeof name,"/data/OpenFrame-Hangar-001-%u-%s.bmp",profile,k?"mid":"real");
        FILE *f=fopen(name,"rb");
        if (f) { fclose(f); continue; }
        if (errno!=ENOENT || !mid || !save_image(name,k?mid:real)) return 0;
    }
    return 1;
}
#endif

int main(void)
{
    sp_scene scene={0};
    sp_renderer *r=NULL;
    sp_effects *effects=NULL;
    int pad=-1;
    const char *error=NULL;
#ifdef SP_EMBEDDED
    LOG("build=12 Hangar RT embedded FG UHD\n");
#elif defined(SP_COMPACT_PAIR)
    LOG("build=11 Hangar RT FG Compact SDK paired scanout 1080p to UHD\n");
#elif defined(SP_COMPACT_GUARD)
    LOG("build=9 Hangar RT FG Compact guarded midpoints 1080p to UHD\n");
#elif defined(SP_COMPACT_DETAIL)
    LOG("build=8 Hangar RT FG Compact adaptive detail 1080p to UHD\n");
#elif defined(SP_COMPACT_STABLE)
    LOG("build=7 Hangar RT FG Compact stable 1080p to UHD\n");
#elif defined(SP_COMPACT)
    LOG("build=6 Hangar RT FG Compact 1080p to UHD\n");
#else
    LOG("build=5 Hangar RT 1080p to UHD FSR 3.1.6\n");
#endif
    if (!budget_open()) goto done;
    if (!sp_load(&scene,"/app0/scene.bin")) { LOG("scene load failed\n"); goto done; }
    LOG("vertices=%u triangles=%u groups=%u\n",scene.vertex_count,scene.index_count/3,scene.groups);
    float poses[6][8];
    memcpy(poses,scene.cameras,sizeof poses);
    r=sp_create(&scene,SP_W,SP_H,&error);
    sp_free(&scene);
    if (!r) { LOG("renderer failed %s\n",error); goto done; }
    LOG("Ray Query ready\n");
    if (!display_open()) { LOG("VideoOut failed\n"); goto done; }
    pad=controller();
    of_fsr_radv_device device;
    if (sp_device(r,&device)) {
        if (!budget_trials(&device)) goto done;
        effects=sp_effects_create(&device,&error);
        budget_record(effects?"reference":"reference-failed",effects,NULL);
    }
    if (!effects) { LOG("effects failed %s\n",error?error:"device"); goto done; }
    sp_effects_control(effects,0);
    int gpu=sp_import_supported(r) && sp_import_display(effects,base);
#ifdef SP_PROFILE
    int automatic=profile_open(gpu);
    if (automatic<0) goto done;
#else
    FILE *prior=fopen(trace_path,"rb");
    int automatic=!prior && errno==ENOENT;
    if (prior) fclose(prior);
#endif
    LOG("direct=%d automatic=%d\n",gpu,automatic);
    sp_pace_clear();
    sp_compare stats={.mode=SP_UP|SP_FG,.capped=1,.sharpness=2};
#ifdef SP_COMPACT
    stats.mode=SP_FG;
#endif
    sp_camera camera={.tour=1};
    sp_pose(&camera,poses,0);
    unsigned shown=0, phase=0, profile=automatic?0:3, frame=0, old=0, up=0;
    float previous[16], clock=0;
    uint64_t last=0, draw_us=0, post_us=0;
    enum { N=180 };
    while (shown<0x7ffffffd) {
        int capture=automatic && frame==N;
        if (capture && !retire(&stats)) break;
        measuring=automatic && !capture;
        direct=gpu && !capture;
        sp_pace_direct(direct);
        unsigned wait=sp_sample_wait(sceKernelGetProcessTime(),flip_time,stats.capped,
                                     pending && !pending_hold,pending_hold,0);
        if (wait) sceKernelUsleep(wait);
        sample_us=sceKernelGetProcessTime();
        float dt=automatic || !last?1.f/30:(sample_us-last)*.000001f;
        last=sample_us;
        if (dt>.1f) dt=.1f;
        sp_input input={0,128,128,128,128,0,0};
        uint64_t report[64]={0};
        if (pad>=0 && !scePadReadState(pad,report) && (report[0]>>32))
            memcpy(&input,report,sizeof input);
        if (input.buttons&0x2000) break;
        int reset=!frame;
        if (automatic) {
            if (!frame) sp_pose(&camera,poses,0);
            input=(sp_input){0,128,128,128,128,0,0};
        } else {
            if ((input.buttons&16) && !up) { profile=(profile+1)%4; reset=1; }
            up=input.buttons&16;
#ifdef SP_COMPACT
            input.buttons&=~0x8040u;
#endif
            reset|=sp_buttons(&stats,input.buttons&~16u);
            camera.locked=stats.locked;
        }
        unsigned pose=camera.pose;
        sp_step(&camera,poses,input,reset?0:dt);
        reset|=pose!=camera.pose;
        if (automatic) clock=frame;
        else if (!camera.locked) clock+=30*dt;
        unsigned tick=(unsigned)clock%300;
        reset|=tick<old;
        if (reset) { phase=0; stats.since=0; }
        sample_camera=profile+1;
        sample_reset=reset;
        float vp[16], jitter[2]={0};
#ifdef SP_COMPACT_STABLE
        if (stats.mode&SP_FG) sp_compact_jitter(phase++,jitter);
#endif
        if (stats.mode&SP_UP) sp_jitter(phase++%32,jitter);
        sp_matrix(&camera,vp);
        hg_frame(r,camera.eye,profile,tick,reset?tick:old);
        old=tick;
        sp_inputs inputs;
        uint64_t start=sceKernelGetProcessTime();
        if (!sp_draw_gpu(r,vp,reset?vp:previous,jitter[0],jitter[1],&inputs,&error)) {
            LOG("draw failed %s\n",error); break;
        }
        uint64_t drawn=sceKernelGetProcessTime();
        memcpy(previous,vp,sizeof vp);
        int fg=!!(stats.mode&SP_FG), hold=stats.capped && !fg;
        struct radv_hud hud;
        stats.notice=profile;
        sp_hud_data(&stats,&hud,automatic);
        sp_output(effects,direct,shown+1,hold,0,direct?&hud:NULL);
        const uint32_t *real=NULL,*mid=NULL;
        if (!sp_effects_run_ex(effects,&inputs,stats.mode&SP_UP,fg,reset,0,stats.sharpness,
                               jitter,dt,tanf(camera.fov*.5f),&real,&mid,&error)) {
#ifdef SP_COMPACT
            budget_record(error?error:"effects-failed",effects,NULL);
#endif
            LOG("effects failed %s\n",error?error:"unknown"); break;
        }
        budget_frame(effects);
#ifndef SP_PROFILE
        if (capture) {
            int ok=capture_pair(profile,real,mid);
            LOG("profile=%u draw_us=%llu post_us=%llu capture=%d\n",profile,
                (unsigned long long)(draw_us/N),(unsigned long long)(post_us/N),ok);
            if (!ok) break;
            frame=0;
            draw_us=post_us=0;
            if (++profile==4) {
                unsigned saved=sp_pace_write(trace_path);
                LOG("complete records=%u expected=%u\n",saved,4*(2*N-1));
                automatic=0;
                profile=3;
                last=0;
            }
            continue;
        }
#endif
        if (automatic) {
            draw_us+=drawn-start;
            post_us+=sceKernelGetProcessTime()-drawn;
        }
        if (!retire(&stats) ||
            (mid && !present(mid,++shown,&stats,automatic,SP_MID,0)) ||
            !present(real,++shown,&stats,automatic,SP_REAL,fg) ||
            (hold && !present(real,++shown,&stats,automatic,SP_HOLD,1))) {
            LOG("flip failed\n"); break;
        }
        frame++;
#ifdef SP_PROFILE
        if (automatic) {
            if ((!mid && frame>1) || !profile_step(effects,&stats,profile+1,frame,N)) {
                LOG("profile failed frame=%u\n",frame);
                break;
            }
            if (frame==N) {
                LOG("lighting=%u draw_us=%llu post_us=%llu\n",profile,
                    (unsigned long long)(draw_us/N),(unsigned long long)(post_us/N));
                frame=0;
                draw_us=post_us=0;
                if (++profile==PROFILE_SECTIONS) {
                    int exact=verify_pairs(r,effects,poses);
                    LOG("profile complete sections=%u exact=%d/%u\n",PROFILE_SECTIONS,exact,2*PROFILE_SECTIONS);
#ifdef SP_BUDGET_AUTORUN
                    budget_record(exact<0?"replay-failed":"completed",effects,NULL);
                    break;
#endif
                    if (exact<0) break;
                    automatic=0;
                    measuring=0;
                    profile=3;
                    last=0;
                }
            }
        }
#endif
    }
done:
#ifdef SP_PROFILE
    if (profile_file) fclose(profile_file);
#endif
    if (pad>=0) scePadClose(pad);
    budget_record("before-release",effects,NULL);
    if (effects) sp_effects_destroy(effects);
    display_close();
    if (r) sp_destroy(r);
    budget_close();
    LOG("requesting shell exit\n");
    sceSystemServiceLoadExec("exit",NULL);
    for (;;) sceKernelUsleep(250000);
}
