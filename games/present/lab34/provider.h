#ifndef PRESENT_LAB34_PROVIDER_H
#define PRESENT_LAB34_PROVIDER_H
#include "owner.h"

/* A linked provider must own a local graphics context and handle any
 * transfer from its cooperating renderer. The seed has already flipped. */
typedef struct {
    struct final_surface a,b;
    VkCommandBuffer cmd;
    VkDevice device;
    const struct radv_resource *mid;
    /* Optional 1080p BGRA8 layer for the newer endpoint. Only alpha 255
     * requests a replacement. The owner marks moving UI as transparent. */
    const struct final_surface *fixed_hud;
} x2_pair;

typedef struct {
    void *user;
    struct radv_context *context;
    PFN_vkGetDeviceProcAddr resolve;
    int (*acquire)(void *,x2_pair *); /* 1 pair, 0 end, negative failure */
    int (*submit_and_wait)(void *,const x2_pair *);
    uint64_t (*present_and_wait)(void *,const x2_pair *,int kind);
    int (*drain)(void *); /* all submissions and scanout leases retired */
    void (*close)(void *);
} x2_provider;

/* Exactly 1 transfers ownership of the session to the caller. On any
 * other result the provider retains responsibility for its cleanup. */
int lab34_connect(int app,x2_provider *provider);
#endif
