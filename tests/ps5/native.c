/* Standalone diagnostic entry for an application linked with PS5_Mesa RADV. */
#define VK_NO_PROTOTYPES
#include "probe.h"

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance, const char *);

int probe_ps5_radv(probe_report *report)
{
    if (!report) return 0;
    *report = (probe_report){.stage = "resolve vkCreateInstance"};
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)
        vk_icdGetInstanceProcAddr(VK_NULL_HANDLE, "vkCreateInstance");
    if (!create) return 0;
    VkApplicationInfo app = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "OpenFrame compute probe", .apiVersion = PROBE_API_TARGET };
    VkInstanceCreateInfo info = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app };
    VkInstance instance;
    report->stage = "create instance";
    report->result = create(&info, NULL, &instance);
    if (report->result != VK_SUCCESS) return 0;
    PFN_vkDestroyInstance destroy = (PFN_vkDestroyInstance)
        vk_icdGetInstanceProcAddr(instance, "vkDestroyInstance");
    PFN_vkEnumeratePhysicalDevices enumerate = (PFN_vkEnumeratePhysicalDevices)
        vk_icdGetInstanceProcAddr(instance, "vkEnumeratePhysicalDevices");
    int ok = 0;
    report->stage = "resolve instance functions";
    if (enumerate && destroy) {
        VkPhysicalDevice gpu;
        uint32_t count = 1;
        report->stage = "enumerate physical devices";
        report->result = enumerate(instance, &count, &gpu);
        if ((report->result == VK_SUCCESS || report->result == VK_INCOMPLETE) && count)
            ok = probe_radv(vk_icdGetInstanceProcAddr, instance, app.apiVersion, gpu, report);
    }
    if (destroy) destroy(instance, NULL);
    return ok;
}
