#include "hud.h"
#include <assert.h>

static int fail_record,fail_completion,records;
void ngp_reset(void) {}
int ngp_complete(void) { return fail_completion; }
int ngp_record(VkCommandBuffer cmd,const struct final_surface *a,
               const struct final_surface *b,const struct radv_resource *dst)
{
    assert(cmd && a && b && dst);
    records++;
    return fail_record;
}

int main(void)
{
    VkDevice device=(VkDevice)(uintptr_t)1;
    VkCommandBuffer cmd=(VkCommandBuffer)(uintptr_t)1;
    x2_owner o={.device=device};
    struct radv_resource r[3]={0};
    for (unsigned i=0;i<3;i++) {
        r[i].buffer=(VkBuffer)(uintptr_t)(i+1);
        r[i].type=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        r[i].size=LAB_WORDS*4;
    }
    struct final_surface a={device,r,7,0,LAB_W,LAB_H,LAB_W*4,VK_FORMAT_B8G8R8A8_SRGB,1};
    struct final_surface b=a;
    b.sequence=1;
    b.resource=r+1;
    struct radv_resource layer=r[0];
    layer.buffer=(VkBuffer)(uintptr_t)4;
    struct final_surface h=b;
    h.resource=&layer;
    x2_pair pair={.device=device,.a=a,.b=b,.mid=r+2};
    assert(valid_hud(&pair));
    pair.fixed_hud=&h;
    assert(valid_hud(&pair));
    h.sequence=0;
    assert(!valid_hud(&pair));
    h.sequence=1;
    h.session++;
    assert(!valid_hud(&pair));
    h.session--;
    h.ready=0;
    assert(!valid_hud(&pair));
    h.ready=1;
    for (unsigned i=0;i<3;i++) {
        h.resource=r+i;
        assert(!valid_hud(&pair));
    }
    assert(!x2_completed(&o) && !x2_displayed(&o,7,1,MID,1));
    assert(!x2_record(&o,cmd,&a,&b,device,r));
    assert(!x2_record(&o,cmd,&a,&b,VK_NULL_HANDLE,r+2));
    b.ready=0;
    assert(!x2_record(&o,cmd,&a,&b,device,r+2));
    b.ready=1;
    --r[2].size;
    assert(!x2_record(&o,cmd,&a,&b,device,r+2) && !records);
    ++r[2].size;
    fail_record=1;
    assert(!x2_record(&o,cmd,&a,&b,device,r+2));
    fail_record=0;
    assert(x2_record(&o,cmd,&a,&b,device,r+2));
    assert(!x2_record(&o,cmd,&a,&b,device,r+2));
    assert(!x2_displayed(&o,7,1,MID,1));
    fail_completion=1;
    x2_owner failed=o;
    assert(!x2_completed(&failed) && !x2_displayed(&failed,7,1,MID,1));
    fail_completion=0;
    assert(x2_completed(&o) && !x2_completed(&o));
    assert(!x2_displayed(&o,7,1,REAL,1));
    assert(!x2_displayed(&o,8,1,MID,1));
    assert(!x2_displayed(&o,7,2,MID,1));
    assert(x2_displayed(&o,7,1,MID,1) && !o.pairs);
    assert(!x2_displayed(&o,7,1,REAL,1));
    assert(x2_displayed(&o,7,1,REAL,2) && o.pairs==1);
    assert(!x2_record(&o,cmd,&a,&b,device,r+2));
    assert(!x2_displayed(&o,7,1,REAL,3) && o.pairs==1);
    return 0;
}
