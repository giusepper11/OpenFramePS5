#ifndef OPENFRAME_READBACK_H
#define OPENFRAME_READBACK_H
#include "probe.h"
#include "../../src/radv/temporal.h"
#include "../../src/radv/generation.h"

struct fg_reference {
    const char *file;
    unsigned groups;
    uint32_t constants[48];
};

struct flow_binding {
    unsigned slot, binding, width, height;
    VkFormat format;
    VkDescriptorType type;
};
struct flow_reference {
    const char *file;
    unsigned level, groups[3], count;
    struct flow_binding bindings[7];
};
void probe_host_visibility(struct barriers fn, VkCommandBuffer cmd);
int probe_temporal(PFN_vkGetDeviceProcAddr get, struct radv_context *c,
                   const struct shader *inventory, uint32_t count,
                   const struct temporal_trace *oracle, const struct flow_reference *expected,
                   const struct fg_reference *fg_expected, probe_report *report);

#define PROBE_SIDE 32
#define PROBE_BYTES (256 + PROBE_SIDE * PROBE_SIDE * 20)

int probe_readback(PFN_vkGetDeviceProcAddr get, VkDevice device,
                   const struct radv_pass *pass, const struct radv_resource *resources,
                   probe_report *report);
#endif
