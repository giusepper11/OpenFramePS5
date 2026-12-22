/* Vulkan replay of a build-time verified NGP1 graph. No native command words. */
#define VK_NO_PROTOTYPES
#include "ngp.h"
#include <string.h>
#include "lab.h"
#include "lab_ngp_input.h"
#include "lab_ngp_tiled.h"
#ifdef LAB_HOST
#include "lab_ngp_output.h"
#endif

struct ng_image { unsigned w,h,format,role; };
struct ng_list { unsigned added,state,first,count; };
struct ng_step { unsigned shader,x,y,count,first; };
struct ng_slot { unsigned binding,kind,edge,nearest,image; };
struct ng_module { const uint32_t *code; size_t bytes; };
#include "ngp_private.h"

#define COUNT(x) (sizeof(x)/sizeof((x)[0]))
#define REQUIRE(x) do { if (!(x)) return __LINE__; } while (0)
#define VK(call) REQUIRE((call)==VK_SUCCESS)
#define SLOT(n,t) {n,VK_DESCRIPTOR_TYPE_##t,1,VK_SHADER_STAGE_COMPUTE_BIT,NULL}
enum { WORK,NEWER,ADDED,OLDER,SCRATCH };
enum { BLOCK,READ,WRITE };
static const VkDescriptorType types[]={VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE};
static const VkFormat formats[]={VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_R8_UNORM,
    VK_FORMAT_R16G16B16A16_SFLOAT,VK_FORMAT_R16G16_SFLOAT,VK_FORMAT_R16_SFLOAT};
static const VkDescriptorSetLayoutBinding input_slots[]={SLOT(0,STORAGE_BUFFER),SLOT(1,STORAGE_IMAGE)};
static const VkDescriptorSetLayoutBinding output_slots[]={SLOT(0,STORAGE_IMAGE),SLOT(1,STORAGE_BUFFER)};
#ifdef LAB_HDR_EXPERIMENT
#define GRAPH_COLOR VK_FORMAT_R16G16B16A16_SFLOAT
#else
#define GRAPH_COLOR VK_FORMAT_R8G8B8A8_UNORM
#endif
static const VkFormat in_fmt[]={VK_FORMAT_UNDEFINED,GRAPH_COLOR};
static const VkFormat out_fmt[]={GRAPH_COLOR,VK_FORMAT_UNDEFINED};
/* Bind the exact validated view range for the shader's array length. */
#ifdef LAB_HDR63
static const uint32_t in_min[]={3840*2160*4,0},out_min[]={0,30*17*65536};
#else
static const uint32_t in_min[]={0,0},out_min[]={0,LAB_WORDS*4};
#endif
static const struct shader input={"input",lab_ngp_input,sizeof lab_ngp_input,input_slots,2,{16,16,1},in_fmt,in_min};
static const struct shader tiled={"tiled",lab_ngp_tiled,sizeof lab_ngp_tiled,output_slots,2,{8,8,1},out_fmt,out_min};
#ifdef LAB_HOST
static const struct shader output={"output",lab_ngp_output,sizeof lab_ngp_output,output_slots,2,{8,8,1},out_fmt,out_min};
#endif

static struct {
    struct radv_context *c;
    struct radv_resource image[COUNT(ng_images)],block[2],result;
    unsigned role[5],state,valid,initialized,width,pending_width;
    uint64_t last,session,pending_last,pending_session;
    struct radv_pass pipeline[COUNT(ng_modules)],input,output,tiled;
    struct shader shaders[COUNT(ng_modules)];
    VkDescriptorSetLayoutBinding layouts[COUNT(ng_modules)][RADV_MAX_SLOTS];
    VkDescriptorSet sets[COUNT(ng_steps)],inputs[2];
    VkDescriptorPool pool;
    VkSampler sampler[2];
    void *mapped;
    struct barriers barrier;
    PFN_vkCmdBindPipeline pipeline_bind;
    PFN_vkCmdBindDescriptorSets set_bind;
    PFN_vkCmdDispatch dispatch;
    PFN_vkCmdUpdateBuffer update;
    PFN_vkCmdClearColorImage clear;
    PFN_vkUnmapMemory unmap;
    PFN_vkInvalidateMappedMemoryRanges invalidate;
} g;

#ifdef LAB_MULTI26
static unsigned multiplier=2,subframe;

int ngp_multiplier(unsigned factor)
{
    if (!g.c || g.pending_session || subframe || factor<2 || factor>4) return 0;
    multiplier=factor;
    ngp_reset();
    return 1;
}
#endif

#ifdef LAB_FLOW14
#if defined(LAB_INTEGRATED16) || defined(LAB_HDR63)
static unsigned flow=33;
#else
static unsigned flow=50;
#endif
static PFN_vkGetDeviceProcAddr resolver;
#define TABLE(name) (flow==33?name##_33:flow==25?name##_25:name)
#define LENGTH(name) (flow==33?COUNT(name##_33):flow==25?COUNT(name##_25):COUNT(name))
/* Switch only between phases after all command buffers have completed. */
int ngp_flow(unsigned next)
{
    if (!g.c || g.pending_session || (next!=50 && next!=33 && next!=25)) return 0;
    if (next==flow) return 1;
    struct radv_context *c=g.c;
    ngp_close();
    flow=next;
    return ngp_open(c,resolver)==0;
}
#else
#define TABLE(name) name
#define LENGTH(name) COUNT(name)
#endif

void ngp_close(void)
{
    struct radv_context *c=g.c;
    if (!c) return;
    if (g.mapped) g.unmap(c->device,g.result.memory);
    if (g.pool) c->DestroyDescriptorPool(c->device,g.pool,NULL);
    radv_retire(c,&g.input);
    radv_retire(c,&g.output);
    radv_retire(c,&g.tiled);
    for (unsigned i=0;i<COUNT(ng_modules);i++) radv_retire(c,g.pipeline+i);
    for (unsigned i=0;i<2;i++) {
        if (g.sampler[i]) c->DestroySampler(c->device,g.sampler[i],NULL);
        radv_release(c,g.block+i);
    }
    for (unsigned i=0;i<LENGTH(ng_images);i++) radv_release(c,g.image+i);
    radv_release(c,&g.result);
    memset(&g,0,sizeof g);
}

static unsigned endpoint(unsigned role,unsigned state)
{
    return g.role[state?role:(role==NEWER?OLDER:NEWER)];
}

static int make_sets(void)
{
    struct radv_context *c=g.c;
    VkDescriptorPoolSize sizes[3]={{types[0],0},{types[1],0},{types[2],0}};
    for (unsigned i=0;i<LENGTH(ng_slots);i++) sizes[TABLE(ng_slots)[i].kind].descriptorCount++;
    VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets=LENGTH(ng_steps),.poolSizeCount=3,.pPoolSizes=sizes};
    VkDescriptorPool handle;
    VK(c->CreateDescriptorPool(c->device,&pool,NULL,&handle));
    g.pool=handle;
    for (unsigned l=0;l<COUNT(ng_lists);l++) {
        const struct ng_list *list=TABLE(ng_lists)+l;
        for (unsigned j=list->first;j<list->first+list->count;j++) {
            const struct ng_step *p=TABLE(ng_steps)+j;
            unsigned k=p->shader;
            struct radv_pass *pipeline=g.pipeline+k;
            if (!pipeline->pipeline) {
                for (unsigned i=0;i<p->count;i++) {
                    const struct ng_slot *s=TABLE(ng_slots)+p->first+i;
                    g.layouts[k][i]=(VkDescriptorSetLayoutBinding){s->binding,types[s->kind],1,
                        VK_SHADER_STAGE_COMPUTE_BIT,NULL};
                }
                g.shaders[k]=(struct shader){.name="NGP",.code=TABLE(ng_modules)[k].code,
                    .bytes=TABLE(ng_modules)[k].bytes,.bindings=g.layouts[k],.count=p->count};
                VK(radv_compile(c,g.shaders+k,pipeline));
            }
            VkDescriptorSetAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                .descriptorPool=g.pool,.descriptorSetCount=1,.pSetLayouts=&pipeline->slots};
            VK(c->AllocateDescriptorSets(c->device,&ai,g.sets+j));
            VkWriteDescriptorSet writes[RADV_MAX_SLOTS];
            VkDescriptorImageInfo images[RADV_MAX_SLOTS];
            VkDescriptorBufferInfo block={g.block[list->added].buffer,0,sizeof ng_block};
            for (unsigned i=0;i<p->count;i++) {
                const struct ng_slot *s=TABLE(ng_slots)+p->first+i;
                writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                    .dstSet=g.sets[j],.dstBinding=s->binding,.descriptorType=types[s->kind],.descriptorCount=1};
                if (s->kind==BLOCK) writes[i].pBufferInfo=&block;
                else {
                    unsigned id=s->image,role=TABLE(ng_images)[id].role;
                    if (role==NEWER || role==OLDER) id=endpoint(role,list->state);
                    images[i]=(VkDescriptorImageInfo){s->kind==READ?g.sampler[s->edge]:VK_NULL_HANDLE,
                        g.image[id].view,VK_IMAGE_LAYOUT_GENERAL};
                    writes[i].pImageInfo=images+i;
                }
            }
            c->UpdateDescriptorSets(c->device,p->count,writes,0,NULL);
        }
    }
    return 0;
}

int ngp_open(struct radv_context *c,PFN_vkGetDeviceProcAddr get)
{
    REQUIRE(!g.c && c && get);
#ifdef LAB_FLOW14
    resolver=get;
    REQUIRE(LENGTH(ng_images)<=COUNT(ng_images) && LENGTH(ng_steps)<=COUNT(ng_steps));
#endif
    g.c=c;
#define LOAD(field,name) g.field=(PFN_vk##name)get(c->device,"vk" #name); REQUIRE(g.field)
    LOAD(barrier.legacy,CmdPipelineBarrier);
    LOAD(pipeline_bind,CmdBindPipeline);
    LOAD(set_bind,CmdBindDescriptorSets);
    LOAD(dispatch,CmdDispatch);
    LOAD(update,CmdUpdateBuffer);
    LOAD(clear,CmdClearColorImage);
    LOAD(unmap,UnmapMemory);
    LOAD(invalidate,InvalidateMappedMemoryRanges);
#undef LOAD
    PFN_vkMapMemory map=(PFN_vkMapMemory)get(c->device,"vkMapMemory");
    REQUIRE(map);
    for (unsigned i=0;i<LENGTH(ng_images);i++) {
        const struct ng_image *im=TABLE(ng_images)+i;
        if (im->role) g.role[im->role]=i;
        VK(radv_allocate(c,g.image+i,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,formats[im->format],
                         (VkExtent3D){im->w,im->h,1},0));
    }
    for (unsigned i=0;i<2;i++) {
        VK(radv_allocate(c,g.block+i,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,VK_FORMAT_UNDEFINED,
                         (VkExtent3D){0},sizeof ng_block));
        VkSamplerAddressMode mode=i?VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER:VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        VkSamplerCreateInfo si={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
            .magFilter=VK_FILTER_LINEAR,.minFilter=VK_FILTER_LINEAR,
            .addressModeU=mode,.addressModeV=mode,.addressModeW=mode,
            .borderColor=VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK};
        VkSampler sampler;
        VK(c->CreateSampler(c->device,&si,NULL,&sampler));
        g.sampler[i]=sampler;
    }
    VK(radv_compile_sets(c,&input,&g.input,2,g.inputs));
    VK(radv_compile(c,&tiled,&g.tiled));
#ifdef LAB_HOST
    VK(radv_allocate(c,&g.result,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,VK_FORMAT_UNDEFINED,
                     (VkExtent3D){0},out_min[1]));
    void *mapped;
    VK(map(c->device,g.result.memory,0,VK_WHOLE_SIZE,0,&mapped));
    g.mapped=mapped;
    VK(radv_compile(c,&output,&g.output));
    const struct radv_resource resources[]={g.image[g.role[ADDED]],g.result};
    REQUIRE(radv_bind(c,&g.output,resources,2));
#endif
    return make_sets();
}

static void run(VkCommandBuffer cmd,const struct radv_pass *p,VkDescriptorSet set,unsigned x,unsigned y)
{
    g.pipeline_bind(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,p->pipeline);
    g.set_bind(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,p->layout,0,1,&set,0,NULL);
    g.dispatch(cmd,x,y,1);
    radv_dependency(g.barrier,cmd);
}

static void execute(VkCommandBuffer cmd,unsigned added)
{
    const struct ng_list *l=TABLE(ng_lists)+2*g.state+added;
    for (unsigned i=l->first;i<l->first+l->count;i++) {
        const struct ng_step *p=TABLE(ng_steps)+i;
        run(cmd,g.pipeline+p->shader,g.sets[i],p->x,p->y);
    }
}

static void clear_graph(VkCommandBuffer cmd)
{
    VkClearColorValue zero={{0}};
    VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    for (unsigned i=0;i<LENGTH(ng_images);i++) {
        VkImage image=g.image[i].image;
        if (!g.initialized) radv_transition(g.barrier,cmd,image,VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,0,
            VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT);
        g.clear(cmd,image,VK_IMAGE_LAYOUT_GENERAL,&zero,1,&range);
    }
    uint32_t phase[COUNT(ng_block)];
    for (unsigned i=0;i<COUNT(phase);i++) phase[i]=TABLE(ng_block)[i];
    phase[5]=0x3f000000u; /* NGP phase_at=20, X2 midpoint 0.5 */
    g.update(cmd,g.block[0].buffer,0,sizeof ng_block,TABLE(ng_block));
    g.update(cmd,g.block[1].buffer,0,sizeof phase,phase);
    radv_dependency(g.barrier,cmd);
    g.state=0;
}

void ngp_reset(void)
{
#ifdef LAB_MULTI26
    subframe=0;
#endif
    g.valid=0;
    g.pending_session=0;
}

int ngp_complete(void)
{
    REQUIRE(g.c && g.pending_session);
#ifdef LAB_MULTI26
    if (++subframe==multiplier-1) subframe=0;
#endif
    g.session=g.pending_session;
    g.last=g.pending_last;
    g.width=g.pending_width;
    g.pending_session=0;
    g.initialized=1;
    g.valid=1;
    return 0;
}

#ifdef LAB_HOST

#ifdef LAB_HDR63
uint64_t ngp_readback63(void) { return g.result.allocation_bytes; }
#endif
const uint32_t *ngp_pixels(void)
{
    VkMappedMemoryRange range={.sType=VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
        .memory=g.result.memory,.size=VK_WHOLE_SIZE};
    if (!g.c || !g.valid || g.invalidate(g.c->device,1,&range)) return NULL;
    return g.mapped;
}

#endif

int ngp_record(VkCommandBuffer cmd,const struct final_surface *a,
               const struct final_surface *b,const struct radv_resource *destination)
{
    if (!cmd || !destination || !g.c || g.pending_session || !ngp_adjacent(a,b) ||
        !ngp_usable(a,g.c->device) || !ngp_usable(b,g.c->device) ||
        a->resource->buffer==b->resource->buffer ||
        destination->buffer==a->resource->buffer || destination->buffer==b->resource->buffer) {
        ngp_reset();
        return __LINE__;
    }
    unsigned first=!g.valid || a->session!=g.session || a->sequence!=g.last || a->width!=g.width;
    unsigned start=first?0:1;
#ifdef LAB_MULTI26
    /* Later fractions reuse both endpoints without advancing history. */
    if (subframe) {
        if (!g.valid || b->session!=g.session || b->sequence!=g.last || b->width!=g.width) {
            ngp_reset();
            return __LINE__;
        }
        first=0;
        start=2;
    }
#endif
    g.valid=0;
    const struct radv_resource dst[]={g.image[g.role[ADDED]],*destination};
    REQUIRE(radv_bind(g.c,&g.tiled,dst,2));
    if (first) clear_graph(cmd);
    for (unsigned i=start;i<2;i++) {
        g.state^=1;
        struct radv_pass in=g.input;
        in.set=g.inputs[g.state];
        struct radv_resource resources[]={*(i?b:a)->resource,g.image[endpoint(NEWER,g.state)]};
        resources[0].size=a->pitch*a->height;
        REQUIRE(radv_bind(g.c,&in,resources,2));
        run(cmd,&in,in.set,240,135);
        execute(cmd,0);
    }
#ifdef LAB_MULTI26
    /* phase_at is byte 20 in the ADDED uniform block only. */
    float fraction=(float)(subframe+1)/multiplier;
    g.update(cmd,g.block[1].buffer,20,sizeof fraction,&fraction);
    radv_dependency(g.barrier,cmd);
#endif
    execute(cmd,1);
#ifdef LAB_HDR63
    run(cmd,&g.tiled,g.tiled.set,480,270);
#else
    run(cmd,&g.tiled,g.tiled.set,240,135);
#endif
#ifdef LAB_HOST
    /* Independent linear reference for the full host comparison. */
#ifdef LAB_HDR63
    run(cmd,&g.output,g.output.set,480,270);
#else
    run(cmd,&g.output,g.output.set,240,135);
#endif
#endif
    g.pending_last=b->sequence;
    g.pending_width=b->width;
    g.pending_session=b->session;
    return 0;
}
