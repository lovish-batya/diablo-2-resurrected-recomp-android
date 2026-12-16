// Host-side Vulkan call mock: ownership, fallback, and dispatch ordering only.
// It is not a GPU execution or visual correctness test.
#include "../xbg_fsr_probe.h"
#include "../xbg_fsr_control_state.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace {
uintptr_t next_handle=1;
template<class T> T handle(){return (T)(next_handle++);}
unsigned dispatches=0,barriers=0,created_images=0,destroyed_images=0,destroyed_pipelines=0;
bool fail_image=false;
bool fail_half_storage=false,fail_half_linear=false,fail_source_sampling=false,fail_usage=false;
bool fail_limits=false;
VkFormat expected_format=VK_FORMAT_R8G8B8A8_UNORM;
int image_successes_before_failure=-1;
struct Barrier { VkPipelineStageFlags src,dst; VkAccessFlags src_access,dst_access; uint32_t images; };
std::vector<Barrier> barrier_events;
}
extern "C" {
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceProperties(VkPhysicalDevice,VkPhysicalDeviceProperties *p) {
    std::memset(p,0,sizeof(*p));p->limits.maxImageDimension2D=8192;
    p->limits.maxComputeWorkGroupCount[0]=p->limits.maxComputeWorkGroupCount[1]=65535;
    p->limits.maxComputeWorkGroupCount[2]=1;p->limits.maxComputeWorkGroupSize[0]=8;
    p->limits.maxComputeWorkGroupSize[1]=8;p->limits.maxComputeWorkGroupSize[2]=1;
    p->limits.maxComputeWorkGroupInvocations=fail_limits?32:64;p->limits.maxPushConstantsSize=128;
    p->limits.maxPerStageDescriptorStorageImages=p->limits.maxDescriptorSetStorageImages=2;
    p->limits.maxPerStageDescriptorSampledImages=p->limits.maxDescriptorSetSampledImages=1;
    p->limits.maxPerStageDescriptorSamplers=p->limits.maxDescriptorSetSamplers=1;
    p->limits.maxBoundDescriptorSets=1;
}
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceMemoryProperties(VkPhysicalDevice,VkPhysicalDeviceMemoryProperties *p) {
    std::memset(p,0,sizeof(*p));p->memoryTypeCount=1;p->memoryTypes[0].propertyFlags=VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
}
VKAPI_ATTR void VKAPI_CALL vkGetPhysicalDeviceFormatProperties(VkPhysicalDevice,VkFormat format,VkFormatProperties *p) {
    std::memset(p,0,sizeof(*p));p->optimalTilingFeatures=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if(format==VK_FORMAT_R16G16B16A16_SFLOAT && fail_half_storage)p->optimalTilingFeatures&=~VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;
    if(format==VK_FORMAT_R16G16B16A16_SFLOAT && fail_half_linear)p->optimalTilingFeatures&=~VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if(format==VK_FORMAT_B10G11R11_UFLOAT_PACK32 && fail_source_sampling)p->optimalTilingFeatures&=~VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
}
VKAPI_ATTR VkResult VKAPI_CALL vkGetPhysicalDeviceImageFormatProperties(VkPhysicalDevice,VkFormat,VkImageType,VkImageTiling,VkImageUsageFlags,VkImageCreateFlags,VkImageFormatProperties *p) {
    if(fail_usage)return VK_ERROR_FORMAT_NOT_SUPPORTED;
    std::memset(p,0,sizeof(*p));p->maxExtent={4096,4096,1};p->maxMipLevels=p->maxArrayLayers=1;
    p->sampleCounts=VK_SAMPLE_COUNT_1_BIT;p->maxResourceSize=1024ull*1024*1024;return VK_SUCCESS;
}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateSampler(VkDevice,const VkSamplerCreateInfo*,const VkAllocationCallbacks*,VkSampler *p){*p=handle<VkSampler>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroySampler(VkDevice,VkSampler,const VkAllocationCallbacks*){}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateDescriptorSetLayout(VkDevice,const VkDescriptorSetLayoutCreateInfo*,const VkAllocationCallbacks*,VkDescriptorSetLayout *p){*p=handle<VkDescriptorSetLayout>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyDescriptorSetLayout(VkDevice,VkDescriptorSetLayout,const VkAllocationCallbacks*){}
VKAPI_ATTR VkResult VKAPI_CALL vkCreatePipelineLayout(VkDevice,const VkPipelineLayoutCreateInfo*,const VkAllocationCallbacks*,VkPipelineLayout *p){*p=handle<VkPipelineLayout>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyPipelineLayout(VkDevice,VkPipelineLayout,const VkAllocationCallbacks*){}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateShaderModule(VkDevice,const VkShaderModuleCreateInfo *ci,const VkAllocationCallbacks*,VkShaderModule *p){assert(ci->codeSize>4);*p=handle<VkShaderModule>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyShaderModule(VkDevice,VkShaderModule,const VkAllocationCallbacks*){}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateComputePipelines(VkDevice,VkPipelineCache,uint32_t n,const VkComputePipelineCreateInfo*,const VkAllocationCallbacks*,VkPipeline *p){assert(n==1);*p=handle<VkPipeline>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyPipeline(VkDevice,VkPipeline,const VkAllocationCallbacks*){++destroyed_pipelines;}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateImage(VkDevice,const VkImageCreateInfo *ci,const VkAllocationCallbacks*,VkImage *p){
    if(fail_image || image_successes_before_failure==0)return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if(image_successes_before_failure>0)--image_successes_before_failure;
    assert(ci->format==expected_format);*p=handle<VkImage>();++created_images;return VK_SUCCESS;
}
VKAPI_ATTR void VKAPI_CALL vkDestroyImage(VkDevice,VkImage,const VkAllocationCallbacks*){++destroyed_images;}
VKAPI_ATTR void VKAPI_CALL vkGetImageMemoryRequirements(VkDevice,VkImage,VkMemoryRequirements *p){std::memset(p,0,sizeof(*p));p->size=4096;p->memoryTypeBits=1;}
VKAPI_ATTR VkResult VKAPI_CALL vkAllocateMemory(VkDevice,const VkMemoryAllocateInfo*,const VkAllocationCallbacks*,VkDeviceMemory *p){*p=handle<VkDeviceMemory>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkFreeMemory(VkDevice,VkDeviceMemory,const VkAllocationCallbacks*){}
VKAPI_ATTR VkResult VKAPI_CALL vkBindImageMemory(VkDevice,VkImage,VkDeviceMemory,VkDeviceSize){return VK_SUCCESS;}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateImageView(VkDevice,const VkImageViewCreateInfo*,const VkAllocationCallbacks*,VkImageView *p){*p=handle<VkImageView>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyImageView(VkDevice,VkImageView,const VkAllocationCallbacks*){}
VKAPI_ATTR VkResult VKAPI_CALL vkCreateDescriptorPool(VkDevice,const VkDescriptorPoolCreateInfo*,const VkAllocationCallbacks*,VkDescriptorPool *p){*p=handle<VkDescriptorPool>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkDestroyDescriptorPool(VkDevice,VkDescriptorPool,const VkAllocationCallbacks*){}
VKAPI_ATTR VkResult VKAPI_CALL vkAllocateDescriptorSets(VkDevice,const VkDescriptorSetAllocateInfo *ci,VkDescriptorSet *p){for(uint32_t n=0;n<ci->descriptorSetCount;n++)p[n]=handle<VkDescriptorSet>();return VK_SUCCESS;}
VKAPI_ATTR void VKAPI_CALL vkUpdateDescriptorSets(VkDevice,uint32_t n,const VkWriteDescriptorSet*,uint32_t,const VkCopyDescriptorSet*){assert(n==2 || n==4);}
VKAPI_ATTR void VKAPI_CALL vkCmdPipelineBarrier(VkCommandBuffer,VkPipelineStageFlags src,VkPipelineStageFlags dst,VkDependencyFlags,uint32_t n,const VkMemoryBarrier *m,uint32_t,const VkBufferMemoryBarrier*,uint32_t count,const VkImageMemoryBarrier *im){
    ++barriers;barrier_events.push_back({src,dst,n?m[0].srcAccessMask:0,n?m[0].dstAccessMask:0,count});
    for(unsigned i=0;i<count;++i){
        assert(im[i].oldLayout==VK_IMAGE_LAYOUT_UNDEFINED && im[i].newLayout==VK_IMAGE_LAYOUT_GENERAL);
        assert(im[i].dstAccessMask==VK_ACCESS_SHADER_WRITE_BIT);
        assert(im[i].srcQueueFamilyIndex==VK_QUEUE_FAMILY_IGNORED && im[i].dstQueueFamilyIndex==VK_QUEUE_FAMILY_IGNORED);
        if(i)assert(im[i].image!=im[0].image);
    }
}
VKAPI_ATTR void VKAPI_CALL vkCmdBindPipeline(VkCommandBuffer,VkPipelineBindPoint,VkPipeline){}
VKAPI_ATTR void VKAPI_CALL vkCmdBindDescriptorSets(VkCommandBuffer,VkPipelineBindPoint,VkPipelineLayout,uint32_t,uint32_t,const VkDescriptorSet*,uint32_t,const uint32_t*){}
VKAPI_ATTR void VKAPI_CALL vkCmdPushConstants(VkCommandBuffer,VkPipelineLayout,VkShaderStageFlags,uint32_t,uint32_t n,const void*){assert(n==64 || n==4);}
VKAPI_ATTR void VKAPI_CALL vkCmdDispatch(VkCommandBuffer,uint32_t x,uint32_t y,uint32_t z){assert(x && y && z==1);++dispatches;}
}
int main(){
    const char *why=nullptr;
    auto ctx=xbg_fsr_probe::create(handle<VkPhysicalDevice>(),handle<VkDevice>(),xbg_fsr_probe::Format::Rgba8,&why);
    assert(ctx && !why);
    auto cmd=handle<VkCommandBuffer>();auto input=handle<VkImageView>();
    auto bad=xbg_fsr_probe::record(ctx,cmd,input,10,10,30,30,0.2f,&why);
    assert(!bad && why && dispatches==0 && created_images==0);
    fail_image=true;
    bad=xbg_fsr_probe::record(ctx,cmd,input,10,10,20,20,0.2f,&why);
    assert(!bad && why && dispatches==0);
    fail_image=false;
    image_successes_before_failure=1;
    bad=xbg_fsr_probe::record(ctx,cmd,input,10,10,20,20,0.2f,&why);
    assert(!bad && dispatches==0 && created_images==1 && destroyed_images==1);
    image_successes_before_failure=-1;created_images=destroyed_images=0;
    auto frame=xbg_fsr_probe::record(ctx,cmd,input,10,10,20,20,0.2f,&why);
    assert(frame && xbg_fsr_probe::view(frame) && !why && dispatches==2 && barriers==3);
    assert(created_images==2 && destroyed_images==0);
    ctx.reset();
    assert(destroyed_pipelines==0); // frame keeps pipelines alive
    frame.reset();
    assert(destroyed_images==2 && destroyed_pipelines==2);
    ctx=xbg_fsr_probe::create(handle<VkPhysicalDevice>(),handle<VkDevice>(),xbg_fsr_probe::Format::Rgba8,&why);
    frame=xbg_fsr_probe::record(ctx,cmd,input,10,10,20,20,0,&why);
    assert(frame && dispatches==3 && barriers==5);
    frame.reset();ctx.reset();
    assert(created_images==3 && destroyed_images==3);
    // Every UI stop runs EASU. Only zero omits the optional RCAS dispatch.
    ctx=xbg_fsr_probe::create(handle<VkPhysicalDevice>(),handle<VkDevice>(),xbg_fsr_probe::Format::Rgba8,&why);
    XbgFsrControl controls;
    for(int level=0;level<5;++level){
        assert(controls.set5(1,level)==0);
        auto s=controls.get();
        unsigned before=dispatches;
        frame=xbg_fsr_probe::record(ctx,cmd,input,10,10,20,20,
                                    XbgFsrControl::strength(s.level),&why);
        assert(frame && !why && dispatches==before+(level?2u:1u));
        frame.reset();
    }
    ctx.reset();
    assert(created_images==destroyed_images);
    using xbg_fsr_probe::Format;
    auto physical=handle<VkPhysicalDevice>();auto device=handle<VkDevice>();
    for(int failure=0;failure<5;++failure){
        fail_half_storage=failure==0;fail_half_linear=failure==1;
        fail_source_sampling=failure==2;fail_usage=failure==3;
        fail_limits=failure==4;
        ctx=xbg_fsr_probe::create(physical,device,Format::PackedFloat,&why);
        assert(!ctx && why);
    }
    fail_half_storage=fail_half_linear=fail_source_sampling=fail_usage=fail_limits=false;
    expected_format=VK_FORMAT_R16G16B16A16_SFLOAT;
    ctx=xbg_fsr_probe::create(physical,device,Format::PackedFloat,&why);
    assert(ctx && !why);
    unsigned previous=dispatches;size_t barrier_start=barrier_events.size();
    frame=xbg_fsr_probe::record(ctx,cmd,input,960,540,1600,900,0.5f,&why);
    assert(frame && !why && dispatches==previous+2);
    assert(barrier_events.size()==barrier_start+3);
    assert(barrier_events[barrier_start].src==VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT &&
           barrier_events[barrier_start].dst==VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT && barrier_events[barrier_start].images==2);
    assert(barrier_events[barrier_start+1].src==VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT &&
           barrier_events[barrier_start+1].dst==VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT &&
           barrier_events[barrier_start+1].src_access==VK_ACCESS_SHADER_WRITE_BIT &&
           barrier_events[barrier_start+1].dst_access==VK_ACCESS_SHADER_READ_BIT);
    assert(barrier_events[barrier_start+2].src==VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT &&
           barrier_events[barrier_start+2].dst==VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT &&
           barrier_events[barrier_start+2].src_access==VK_ACCESS_SHADER_WRITE_BIT &&
           barrier_events[barrier_start+2].dst_access==VK_ACCESS_SHADER_READ_BIT);
    ctx.reset();frame.reset();
    assert(created_images==destroyed_images);
    ctx=xbg_fsr_probe::create(physical,device,Format::PackedFloat,&why);
    assert(ctx && !why);
    previous=dispatches;
    frame=xbg_fsr_probe::record(ctx,cmd,input,960,540,5000,900,0.5f,&why);
    assert(!frame && why && dispatches==previous);
    image_successes_before_failure=1;
    frame=xbg_fsr_probe::record(ctx,cmd,input,960,540,1600,900,0.5f,&why);
    assert(!frame && why && dispatches==previous);
    image_successes_before_failure=-1;
    frame=xbg_fsr_probe::record(ctx,cmd,input,960,540,1600,900,0.0f,&why);
    assert(frame && !why && dispatches==previous+1);
    ctx.reset();frame.reset();
    assert(created_images==destroyed_images);
}
