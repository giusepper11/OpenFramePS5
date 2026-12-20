const char *extensions[]={"VK_KHR_acceleration_structure","VK_KHR_ray_query",
    "VK_KHR_deferred_host_operations","VK_KHR_buffer_device_address","VK_EXT_external_memory_host"};
VkPhysicalDeviceRayQueryFeaturesKHR rq={TYPE(PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR)};
VkPhysicalDeviceAccelerationStructureFeaturesKHR accel={
    TYPE(PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR),.pNext=&rq};
VkPhysicalDeviceBufferDeviceAddressFeatures address={
    TYPE(PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES),.pNext=&accel};
VkPhysicalDeviceFeatures2 query={TYPE(PHYSICAL_DEVICE_FEATURES_2),.pNext=&address};
PFN_vkGetPhysicalDeviceFeatures2 get=(PFN_vkGetPhysicalDeviceFeatures2)
    RESOLVE(r->instance,"vkGetPhysicalDeviceFeatures2");
if (!get) FAIL("Vulkan feature query");
get(gpu,&query);
if (!rq.rayQuery || !accel.accelerationStructure || !address.bufferDeviceAddress)
    FAIL("Hangar requires rayQuery, accelerationStructure and bufferDeviceAddress");
address.bufferDeviceAddressCaptureReplay=address.bufferDeviceAddressMultiDevice=0;
accel.accelerationStructureCaptureReplay=accel.accelerationStructureIndirectBuild=0;
accel.accelerationStructureHostCommands=accel.descriptorBindingAccelerationStructureUpdateAfterBind=0;
dc.pNext=&address;
dc.ppEnabledExtensionNames=extensions;
dc.enabledExtensionCount=r->import_host?5:4;
r->CreateAccelerationStructureKHR=(PFN_vkCreateAccelerationStructureKHR)RESOLVE(r->instance,"vkCreateAccelerationStructureKHR");
if (!r->CreateAccelerationStructureKHR) FAIL("vkCreateAccelerationStructureKHR");
r->DestroyAccelerationStructureKHR=(PFN_vkDestroyAccelerationStructureKHR)RESOLVE(r->instance,"vkDestroyAccelerationStructureKHR");
if (!r->DestroyAccelerationStructureKHR) FAIL("vkDestroyAccelerationStructureKHR");
r->GetAccelerationStructureBuildSizesKHR=(PFN_vkGetAccelerationStructureBuildSizesKHR)RESOLVE(r->instance,"vkGetAccelerationStructureBuildSizesKHR");
if (!r->GetAccelerationStructureBuildSizesKHR) FAIL("vkGetAccelerationStructureBuildSizesKHR");
r->GetAccelerationStructureDeviceAddressKHR=(PFN_vkGetAccelerationStructureDeviceAddressKHR)RESOLVE(r->instance,"vkGetAccelerationStructureDeviceAddressKHR");
if (!r->GetAccelerationStructureDeviceAddressKHR) FAIL("vkGetAccelerationStructureDeviceAddressKHR");
r->CmdBuildAccelerationStructuresKHR=(PFN_vkCmdBuildAccelerationStructuresKHR)RESOLVE(r->instance,"vkCmdBuildAccelerationStructuresKHR");
if (!r->CmdBuildAccelerationStructuresKHR) FAIL("vkCmdBuildAccelerationStructuresKHR");
r->GetBufferDeviceAddress=(PFN_vkGetBufferDeviceAddress)RESOLVE(r->instance,"vkGetBufferDeviceAddress");
if (!r->GetBufferDeviceAddress) FAIL("vkGetBufferDeviceAddress");
