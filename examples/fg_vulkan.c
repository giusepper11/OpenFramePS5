/* One context per stream. The application owns the device, images and GPU fence. */
#include <openframe/fg_vulkan.h>

of_fg_context *example_open(const of_fsr_radv_device *device, uint64_t available,
                            const char **error)
{
    of_fg_config config={.width=1920,.height=1080,.borrow_inputs=1};
    config.budget=of_fg_required(device,&config);
    if (!config.budget || config.budget>available || config.budget>of_fg_budget()) {
        *error="FG profile unavailable";
        return NULL;
    }
    return of_fg_create_ex(device,&config,error);
}

/* Call inside a recording command buffer after rendering, outside a render pass.
 * Provide depth_view, previous_depth_view, motion_view, front, reactive_view,
 * output and output_view, plus camera metadata. Keep the images in GENERAL. */
int example_record(of_fg_context *context, VkCommandBuffer commands,
                   const of_fg_frame *frame, int *has_midpoint, const char **error)
{
    return of_fg_record(context,commands,frame,has_midpoint,error);
}

/* Submit once in the host. Only after its fence signals may history rotate. */
int example_retire(of_fg_context *context)
{
    return of_fg_complete(context);
}

void example_close(of_fg_context *context)
{
    of_fg_destroy(context);
}
