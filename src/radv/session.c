/* Optional fixed-profile adapter for a borrowed device. */
#define VK_NO_PROTOTYPES
#define OF_ENABLE_RADV
#include <openframe/fsr31.h>
#include "playback.h"
#include <stdlib.h>
#define OF_SHADERS_ONLY
#include "inventory.h"

struct of_fsr_radv_session {
    struct radv_context context;
    PFN_vkGetDeviceProcAddr get;
    struct barriers barriers;
    uint32_t family, bits;
    float period;
    VkQueue queue;
};

of_fsr_status of_fsr_radv_open(const of_fsr_radv_device *d, of_fsr_radv_session **out)
{
    if (!out || !d || d->size < sizeof *d) return OF_BAD_DESCRIPTOR;
    if (d->version != OF_FSR_VERSION) return OF_BAD_VERSION;
    if (!d->device || !d->instance || !d->physical || !d->resolve ||
        d->synchronization2 < 0 || d->synchronization2 > 2) return OF_NO_BACKEND;
    of_fsr_radv_session tmp = {0};
    tmp.context.device = d->device;
#define INSTANCE(fn) PFN_vk##fn fn = (PFN_vk##fn)d->resolve(d->instance,"vk" #fn); \
    if (!fn) return OF_NO_BACKEND;
    INSTANCE(GetDeviceProcAddr)
    INSTANCE(GetPhysicalDeviceMemoryProperties)
    INSTANCE(GetPhysicalDeviceQueueFamilyProperties)
    INSTANCE(GetPhysicalDeviceProperties)
    tmp.get = GetDeviceProcAddr;
#define PROC(fn) (PFN_vk##fn)tmp.get(d->device,"vk" #fn)
#define FETCH(fn) tmp.context.fn = PROC(fn); if (!tmp.context.fn) return OF_NO_BACKEND;
    RADV_FUNCTIONS(FETCH)
    tmp.barriers.legacy = PROC(CmdPipelineBarrier);
    if (d->synchronization2)
        tmp.barriers.modern = (PFN_vkCmdPipelineBarrier2)tmp.get(d->device,
            d->synchronization2 == 1 ? "vkCmdPipelineBarrier2" : "vkCmdPipelineBarrier2KHR");
    PFN_vkGetDeviceQueue queue = PROC(GetDeviceQueue);
    if (!queue || !tmp.barriers.legacy || (d->synchronization2 && !tmp.barriers.modern))
        return OF_NO_BACKEND;
    VkQueueFamilyProperties families[32];
    uint32_t n = 32;
    GetPhysicalDeviceQueueFamilyProperties(d->physical,&n,families);
    if (d->family >= n || !(families[d->family].queueFlags & VK_QUEUE_COMPUTE_BIT))
        return OF_NO_BACKEND;
    tmp.family = d->family;
    tmp.bits = families[d->family].timestampValidBits;
    VkPhysicalDeviceProperties props;
    GetPhysicalDeviceProperties(d->physical,&props);
    tmp.period = props.limits.timestampPeriod;
    GetPhysicalDeviceMemoryProperties(d->physical,&tmp.context.memory);
    queue(d->device,d->family,0,&tmp.queue);
    if (!tmp.queue) return OF_NO_BACKEND;
    of_fsr_radv_session *session = malloc(sizeof *session);
    if (!session) return OF_FAILED;
    *session = tmp;
    *out = session;
    return OF_FSR_OK;
}

of_fsr_status of_fsr_radv_create(of_fsr_radv_session *s, uint64_t view, void *presentation,
                                 of_fsr_mode mode, of_fsr_context **out)
{
    if (!s || !out) return OF_BAD_DESCRIPTOR;
    if (s->context.clients) return OF_PENDING;
    of_fsr_config config = {OF_FSR_VERSION,sizeof config,view,s->context.device,s->queue,presentation};
    if (mode == OF_BYPASS) return of_fsr_create(&config,out);
    if ((unsigned)mode > OF_COMBINED) return OF_UNSUPPORTED_MODE;
    s->context.peak = s->context.gpu_ns = 0;
    return playback_create(&s->context,s->get,s->barriers,inventory,sizeof inventory/sizeof inventory[0],
                           s->family,s->period,s->bits,&config,mode,out);
}

of_fsr_status of_fsr_radv_metrics(of_fsr_radv_session *s, uint64_t *gpu_ns, uint64_t *peak_bytes)
{
    if (!s || !gpu_ns || !peak_bytes) return OF_BAD_DESCRIPTOR;
    if (!s->context.clients) return OF_BAD_STATE;
    playback_metrics(&s->context,gpu_ns,peak_bytes);
    return OF_FSR_OK;
}

of_fsr_status of_fsr_radv_close(of_fsr_radv_session **session)
{
    if (!session || !*session) return OF_BAD_DESCRIPTOR;
    struct radv_context *c = &(*session)->context;
    if (c->clients || c->live || c->allocated) return OF_PENDING;
    free(*session);
    *session = NULL;
    return OF_FSR_OK;
}
