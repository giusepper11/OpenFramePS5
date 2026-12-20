static void setup_timers(TIMER_OWNER *e, const of_fsr_radv_device *d)
{
    PFN_vkGetPhysicalDeviceProperties props=(PFN_vkGetPhysicalDeviceProperties)
        d->resolve(d->instance,"vkGetPhysicalDeviceProperties");
    PFN_vkGetPhysicalDeviceQueueFamilyProperties families=(PFN_vkGetPhysicalDeviceQueueFamilyProperties)
        d->resolve(d->instance,"vkGetPhysicalDeviceQueueFamilyProperties");
    PFN_vkCreateQueryPool create=(PFN_vkCreateQueryPool)e->get(d->device,"vkCreateQueryPool");
    e->destroy_queries=(PFN_vkDestroyQueryPool)e->get(d->device,"vkDestroyQueryPool");
    e->reset_queries=(PFN_vkCmdResetQueryPool)e->get(d->device,"vkCmdResetQueryPool");
    e->stamp=(PFN_vkCmdWriteTimestamp)e->get(d->device,"vkCmdWriteTimestamp");
    e->query_results=(PFN_vkGetQueryPoolResults)e->get(d->device,"vkGetQueryPoolResults");
    if (!create || !e->destroy_queries || !e->reset_queries || !e->stamp ||
        !e->query_results || !props || !families) return;
    VkPhysicalDeviceProperties info;
    VkQueueFamilyProperties queues[32];
    uint32_t n=32;
    families(d->physical,&n,queues);
    if (d->family>=n) return;
    unsigned bits=queues[d->family].timestampValidBits;
    if (!bits || bits>64) return;
    props(d->physical,&info);
    if (!(info.limits.timestampPeriod>0)) return;
    e->ns_per_tick=info.limits.timestampPeriod;
    e->tick_mask=UINT64_MAX>>(64-bits);
#ifdef SP_PROFILE
    e->timestamp_bits=bits;
#endif
    VkQueryPoolCreateInfo qi={.sType=VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
        .queryType=VK_QUERY_TYPE_TIMESTAMP,.queryCount=QUERY_COUNT};
    VkQueryPool pool;
    if (!create(d->device,&qi,NULL,&pool)) e->queries=pool;
}
