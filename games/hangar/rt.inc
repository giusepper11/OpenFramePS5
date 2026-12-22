/* One immutable BLAS per rigid batch. Only the small TLAS changes per frame.
 * The shared renderer waits for queue completion before host writes. */
static VkDeviceAddress hg_address(sp_renderer *r,struct buffer *b)
{
    VkBufferDeviceAddressInfo info={TYPE(BUFFER_DEVICE_ADDRESS_INFO),.buffer=b->handle};
    return r->GetBufferDeviceAddress(r->device,&info);
}

static VkAccelerationStructureBuildGeometryInfoKHR hg_info(sp_renderer *r,unsigned i)
{
    return (VkAccelerationStructureBuildGeometryInfoKHR){
        TYPE(ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR),
        .type=i==r->groups ? VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR :
                             VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
        .flags=VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
        .mode=VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .dstAccelerationStructure=r->as[i],.geometryCount=1,.pGeometries=r->geom+i,
        .scratchData.deviceAddress=r->scratch_address};
}

static void hg_build(sp_renderer *r,unsigned i)
{
    VkAccelerationStructureBuildGeometryInfoKHR info=hg_info(r,i);
    VkAccelerationStructureBuildRangeInfoKHR range={
        .primitiveCount=i==r->groups?r->groups:r->counts[i]/3};
    const VkAccelerationStructureBuildRangeInfoKHR *ranges=&range;
    r->CmdBuildAccelerationStructuresKHR(r->cmd,1,&info,&ranges);
    VkMemoryBarrier barrier={TYPE(MEMORY_BARRIER),
        .srcAccessMask=VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
        .dstAccessMask=VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR |
                       VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR};
    r->vkCmdPipelineBarrier(r->cmd,VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
        VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0,1,&barrier,0,NULL,0,NULL);
}

void hg_frame(sp_renderer *r,const float eye[3],unsigned profile,unsigned current,unsigned previous)
{
    r->profile=profile;
    float *data=r->transforms.map;
    memcpy(data,eye,12);
    data[3]=(float)profile;
    VkAccelerationStructureInstanceKHR *instances=r->instances.map;
    for (unsigned i=0;i<r->groups;i++) {
        float *now=r->tracks+12*((current%r->frames)*r->groups+i);
        float *old=r->tracks+12*((previous%r->frames)*r->groups+i);
#ifdef LAB_COMPARE72
        extern unsigned half72;
        float midpoint[12];
        if (half72) {
            /* Approximate half a tick from adjacent baked transforms.
             * The foreground occluder translates without rotation here. */
            const float *next=r->tracks+12*(((current+1)%r->frames)*r->groups+i);
            for (unsigned k=0;k<12;k++) midpoint[k]=.5f*(now[k]+next[k]);
            old=now=midpoint;
        }
#endif
        memcpy(data+4+24*i,now,48);
        memcpy(data+16+24*i,old,48);
        memcpy(&instances[i].transform,now,48);
    }
}

static int hg_init(sp_renderer *r,const sp_scene *s)
{
    r->groups=s->groups;
    r->frames=s->frames;
    size_t bytes=48*r->groups*r->frames;
    r->tracks=malloc(bytes);
    if (!r->tracks) FAIL("animation data");
    memcpy(r->tracks,s->tracks,bytes);
    if (!buffer(r,&r->transforms,16+96*r->groups,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,NULL) ||
        !buffer(r,&r->instances,sizeof(VkAccelerationStructureInstanceKHR)*r->groups,
            VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,NULL)) return 0;
    VkAccelerationStructureInstanceKHR *instances=r->instances.map;
    VkDeviceSize scratch=0;
    unsigned first=0;
    for (unsigned i=0;i<=r->groups;i++) {
        VkAccelerationStructureGeometryKHR *g=r->geom+i;
        g->sType=VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
        unsigned count=r->groups;
        if (i==r->groups) {
            g->geometryType=VK_GEOMETRY_TYPE_INSTANCES_KHR;
            g->geometry.instances=(VkAccelerationStructureGeometryInstancesDataKHR){
                TYPE(ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR),
                .data.deviceAddress=hg_address(r,&r->instances)};
        } else {
            r->first[i]=first;
            r->counts[i]=s->counts[i];
            count=s->counts[i]/3;
            g->geometryType=VK_GEOMETRY_TYPE_TRIANGLES_KHR;
            g->flags=VK_GEOMETRY_OPAQUE_BIT_KHR;
            g->geometry.triangles=(VkAccelerationStructureGeometryTrianglesDataKHR){
                TYPE(ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR),
                .vertexFormat=VK_FORMAT_R32G32B32_SFLOAT,.vertexStride=36,.maxVertex=s->vertex_count-1,
                .vertexData.deviceAddress=hg_address(r,&r->vertices),.indexType=VK_INDEX_TYPE_UINT32,
                .indexData.deviceAddress=hg_address(r,&r->indices)+4ull*first};
            first+=s->counts[i];
        }
        VkAccelerationStructureBuildGeometryInfoKHR info=hg_info(r,i);
        VkAccelerationStructureBuildSizesInfoKHR sizes={TYPE(ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR)};
        r->GetAccelerationStructureBuildSizesKHR(r->device,VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
                                                 &info,&count,&sizes);
        if (scratch<sizes.buildScratchSize) scratch=sizes.buildScratchSize;
        if (!buffer(r,r->storage+i,sizes.accelerationStructureSize,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR|VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,NULL))
            return 0;
        VkAccelerationStructureCreateInfoKHR ci={TYPE(ACCELERATION_STRUCTURE_CREATE_INFO_KHR),
            .type=info.type,.size=sizes.accelerationStructureSize,.buffer=r->storage[i].handle};
        CHECK(r->CreateAccelerationStructureKHR(r->device,&ci,NULL,r->as+i));
        if (i<r->groups) {
            VkAccelerationStructureDeviceAddressInfoKHR ai={
                TYPE(ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR),.accelerationStructure=r->as[i]};
            instances[i]=(VkAccelerationStructureInstanceKHR){.instanceCustomIndex=r->first[i],.mask=255,
                .accelerationStructureReference=r->GetAccelerationStructureDeviceAddressKHR(r->device,&ai)};
        }
    }
    if (!buffer(r,&r->scratch,scratch+255,VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,NULL) || !begin(r)) return 0;
    r->scratch_address=(hg_address(r,&r->scratch)+255)&~255ull;
    for (unsigned i=0;i<r->groups;i++) hg_build(r,i);
    hg_frame(r,s->cameras[0],0,0,0);
    hg_build(r,r->groups);
    if (!submit(r)) return 0;
    VkWriteDescriptorSetAccelerationStructureKHR as={TYPE(WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR),
        .accelerationStructureCount=1,.pAccelerationStructures=r->as+r->groups};
    VkWriteDescriptorSet writes[4]={{TYPE(WRITE_DESCRIPTOR_SET),.pNext=&as,.dstSet=r->set,.dstBinding=1,
        .descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR}};
    VkDescriptorBufferInfo buffers[]={{r->transforms.handle,0,VK_WHOLE_SIZE},
        {r->vertices.handle,0,VK_WHOLE_SIZE},{r->indices.handle,0,VK_WHOLE_SIZE}};
    for (unsigned i=0;i<3;i++)
        writes[i+1]=(VkWriteDescriptorSet){TYPE(WRITE_DESCRIPTOR_SET),.dstSet=r->set,.dstBinding=i+2,
            .descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=buffers+i};
    r->vkUpdateDescriptorSets(r->device,4,writes,0,NULL);
    return 1;
}

static void hg_cleanup(sp_renderer *r)
{
    for (unsigned i=r->groups+1;i--;) {
        if (r->as[i]) r->DestroyAccelerationStructureKHR(r->device,r->as[i],NULL);
        free_buffer(r,r->storage+i);
    }
    free_buffer(r,&r->scratch);
    free_buffer(r,&r->instances);
    free_buffer(r,&r->transforms);
    free(r->tracks);
}
