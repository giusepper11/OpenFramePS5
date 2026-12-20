/* Synthetic timestamp checks. Compile this unit instead of effects.c in
 * the SP_PROFILE host build. No physical GPU is required. */
#include "effects.c"
#include <assert.h>

static VkResult result;
static unsigned written;

static VKAPI_ATTR void VKAPI_CALL stamp(VkCommandBuffer cmd,VkPipelineStageFlagBits stage,
                                        VkQueryPool pool,uint32_t index)
{
    (void)cmd;
    assert(stage==VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT && pool);
    assert(index==4+written && index<QUERY_COUNT);
    ++written;
}

static VKAPI_ATTR VkResult VKAPI_CALL read_ticks(VkDevice dev,VkQueryPool pool,uint32_t first,
        uint32_t count,size_t bytes,void *data,VkDeviceSize stride,VkQueryResultFlags flags)
{
    (void)dev;
    assert(pool && !first && count==4+written && bytes>=count*8);
    assert(stride==8 && flags==VK_QUERY_RESULT_64_BIT);
    uint64_t *t=data;
    t[0]=0xfffffff0u;
    t[1]=8;
    t[2]=12;
    t[3]=20;
    for (unsigned i=0;i<written;i++) t[i+4]=8+i*4;
    return result;
}

int main(void)
{
    sp_effects e={0};
    /* The input exchange must give layers this frame's depth and keep
     * three owners distinct, including after a second frame. */
    struct radv_resource *t=e.temporal.slots,*g=e.generation.slots;
    t[DEPTH].image=(VkImage)(uintptr_t)1;
    g[FG_DEPTH].image=(VkImage)(uintptr_t)2;
    e.layers.old_depth.image=(VkImage)(uintptr_t)3;
    exchange_input(t+DEPTH,g+FG_DEPTH);
    rotate_depth(&e);
    assert(e.layers.old_depth.image==(VkImage)(uintptr_t)1);
    assert(t[DEPTH].image==(VkImage)(uintptr_t)2);
    exchange_input(t+DEPTH,g+FG_DEPTH);
    rotate_depth(&e);
    assert(e.layers.old_depth.image==(VkImage)(uintptr_t)2);
    assert(t[DEPTH].image==(VkImage)(uintptr_t)3);
    assert(g[FG_DEPTH].image==(VkImage)(uintptr_t)1);
    assert(fg_needs_clear(FG_LAST_DEPTH) && fg_needs_clear(FG_MID_DEPTH));
    assert(fg_needs_clear(FG_X) && fg_needs_clear(FG_OY) && fg_needs_clear(FG_COLOR));
    assert(!fg_needs_clear(FG_RESULT) && !fg_needs_clear(FG_MASK));
    sp_profile_reset(&e);
    finish_timers(&e,1);
    assert(e.profile.frames==1 && !e.profile.valid && !e.timed);
    e.queries=(VkQueryPool)(uintptr_t)1;
    e.query_results=read_ticks;
    e.stamp=stamp;
    e.tick_mask=UINT32_MAX;
    e.ns_per_tick=2.5;
    profile_end(&e,VK_NULL_HANDLE,"kernel",2);
    profile_end(&e,VK_NULL_HANDLE,"kernel",1);
    result=VK_NOT_READY;
    finish_timers(&e,1);
    assert(!e.profile.valid && !e.profile.rows[0].samples && !e.timed);
    result=VK_SUCCESS;
    finish_timers(&e,1);
    assert(e.timed && e.profile.valid==1 && e.profile.count==2);
    assert(e.profile.rows[0].sum==60 && e.profile.rows[1].sum==10);
    e.profile.used=written=0;
    profile_end(&e,VK_NULL_HANDLE,"kernel",1);
    finish_timers(&e,1);
    const struct pass_cost *s=e.profile.rows+1;
    assert(s->sum==70 && s->min==10 && s->max==60 && s->samples==2);
    sp_profile_reset(&e);
    written=0;
    for (unsigned i=0;i<=PROFILE_STEPS;i++) profile_end(&e,VK_NULL_HANDLE,"kernel",0);
    assert(written==PROFILE_STEPS && e.profile.overflow);
    finish_timers(&e,1);
    assert(!e.profile.valid && !e.profile.rows[0].samples);
    return 0;
}
