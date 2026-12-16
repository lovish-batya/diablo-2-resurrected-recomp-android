#include "xbg_fsr_probe.h"
#include "../fsr1/constants.hpp"
#include "xbg_fsr_spv.h"
#include <algorithm>

namespace xbg_fsr_probe {

struct Shared {
    VkPhysicalDevice physical{};
    VkDevice device{};
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceMemoryProperties memory{};
    VkImageFormatProperties image_limits{};
    Format format{};
    VkFormat intermediate{};
    VkSampler sampler{};
    VkDescriptorSetLayout easu_set{}, rcas_set{};
    VkPipelineLayout easu_layout{}, rcas_layout{};
    VkPipeline easu{}, rcas{};
    ~Shared() {
        if (easu) vkDestroyPipeline(device, easu, nullptr);
        if (rcas) vkDestroyPipeline(device, rcas, nullptr);
        if (easu_layout) vkDestroyPipelineLayout(device, easu_layout, nullptr);
        if (rcas_layout) vkDestroyPipelineLayout(device, rcas_layout, nullptr);
        if (easu_set) vkDestroyDescriptorSetLayout(device, easu_set, nullptr);
        if (rcas_set) vkDestroyDescriptorSetLayout(device, rcas_set, nullptr);
        if (sampler) vkDestroySampler(device, sampler, nullptr);
    }
};

struct Image {
    VkImage image{};
    VkImageView view{};
    VkDeviceMemory memory{};
};
struct Frame {
    Context context;
    Image images[2]{};
    VkDescriptorPool pool{};
    VkImageView result{};
    ~Frame() {
        VkDevice d=context->device;
        if (pool) vkDestroyDescriptorPool(d,pool,nullptr);
        for (auto &i:images) {
            if (i.view) vkDestroyImageView(d,i.view,nullptr);
            if (i.image) vkDestroyImage(d,i.image,nullptr);
            if (i.memory) vkFreeMemory(d,i.memory,nullptr);
        }
    }
};

static bool layout_and_pipeline(Shared &s, bool easu) {
    VkDescriptorSetLayoutBinding b[2]{};
    b[0]={easu?1u:0u,VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
    b[1]={easu?2u:1u,easu?VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo di{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    di.bindingCount=2;di.pBindings=b;
    VkDescriptorSetLayout &set=easu?s.easu_set:s.rcas_set;
    VkPipelineLayout &layout=easu?s.easu_layout:s.rcas_layout;
    VkPipeline &pipeline=easu?s.easu:s.rcas;
    if(vkCreateDescriptorSetLayout(s.device,&di,nullptr,&set)!=VK_SUCCESS)return false;
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,easu?64u:4u};
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount=1;li.pSetLayouts=&set;li.pushConstantRangeCount=1;li.pPushConstantRanges=&range;
    if(vkCreatePipelineLayout(s.device,&li,nullptr,&layout)!=VK_SUCCESS)return false;
    VkShaderModuleCreateInfo mi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    if(s.format==Format::PackedFloat){
        mi.pCode=easu?xbg_fsr_easu_float_spv:xbg_fsr_rcas_float_spv;
        mi.codeSize=easu?sizeof(xbg_fsr_easu_float_spv):sizeof(xbg_fsr_rcas_float_spv);
    }else{
        mi.pCode=easu?xbg_fsr_easu_spv:xbg_fsr_rcas_spv;
        mi.codeSize=easu?sizeof(xbg_fsr_easu_spv):sizeof(xbg_fsr_rcas_spv);
    }
    VkShaderModule module{};
    if(vkCreateShaderModule(s.device,&mi,nullptr,&module)!=VK_SUCCESS)return false;
    VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    ci.stage={VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    ci.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;ci.stage.module=module;ci.stage.pName="main";ci.layout=layout;
    VkResult r=vkCreateComputePipelines(s.device,VK_NULL_HANDLE,1,&ci,nullptr,&pipeline);
    vkDestroyShaderModule(s.device,module,nullptr);
    return r==VK_SUCCESS;
}

Context create(VkPhysicalDevice physical,VkDevice device,Format format,const char **error) {
    auto fail=[&](const char *why)->Context{if(error)*error=why;return {};};
    if(!physical || !device)return fail("invalid Vulkan device");
    if(format!=Format::Rgba8 && format!=Format::PackedFloat)return fail("unsupported FSR format");
    auto s=std::make_shared<Shared>();s->physical=physical;s->device=device;s->format=format;
    s->intermediate=format==Format::PackedFloat?VK_FORMAT_R16G16B16A16_SFLOAT:VK_FORMAT_R8G8B8A8_UNORM;
    vkGetPhysicalDeviceProperties(physical,&s->properties);
    vkGetPhysicalDeviceMemoryProperties(physical,&s->memory);
    const auto &limits=s->properties.limits;
    if(limits.maxComputeWorkGroupInvocations<64 || limits.maxComputeWorkGroupSize[0]<8 ||
       limits.maxComputeWorkGroupSize[1]<8 || !limits.maxComputeWorkGroupSize[2] ||
       !limits.maxComputeWorkGroupCount[2] || limits.maxPushConstantsSize<64 ||
       limits.maxPerStageDescriptorStorageImages<2 || limits.maxDescriptorSetStorageImages<2 ||
       !limits.maxPerStageDescriptorSampledImages || !limits.maxDescriptorSetSampledImages ||
       !limits.maxPerStageDescriptorSamplers || !limits.maxDescriptorSetSamplers ||
       !limits.maxBoundDescriptorSets)return fail("FSR device limits unsupported");
    const VkFormat source=format==Format::PackedFloat?VK_FORMAT_B10G11R11_UFLOAT_PACK32:VK_FORMAT_R8G8B8A8_UNORM;
    VkFormatProperties fp{};vkGetPhysicalDeviceFormatProperties(physical,s->intermediate,&fp);
    constexpr VkFormatFeatureFlags needed=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if((fp.optimalTilingFeatures&needed)!=needed)return fail("FSR intermediate format unsupported");
    vkGetPhysicalDeviceFormatProperties(physical,source,&fp);
    constexpr VkFormatFeatureFlags sampled=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
        VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    if((fp.optimalTilingFeatures&sampled)!=sampled)return fail("FSR source sampling unsupported");
    if(vkGetPhysicalDeviceImageFormatProperties(physical,s->intermediate,
       VK_IMAGE_TYPE_2D,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,0,&s->image_limits)!=VK_SUCCESS ||
       !(s->image_limits.sampleCounts&VK_SAMPLE_COUNT_1_BIT) ||
       !s->image_limits.maxMipLevels || !s->image_limits.maxArrayLayers)
        return fail("FSR intermediate image usage unsupported");
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    si.magFilter=si.minFilter=VK_FILTER_LINEAR;si.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU=si.addressModeV=si.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if(vkCreateSampler(device,&si,nullptr,&s->sampler)!=VK_SUCCESS)return fail("sampler creation failed");
    if(!layout_and_pipeline(*s,true) || !layout_and_pipeline(*s,false))return fail("FSR pipeline creation failed");
    if(error)*error=nullptr;
    return s;
}

static bool make_image(Frame &f,Image &im,uint32_t w,uint32_t h) {
    Shared &s=*f.context;
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType=VK_IMAGE_TYPE_2D;ci.format=s.intermediate;
    ci.extent={w,h,1};ci.mipLevels=ci.arrayLayers=1;ci.samples=VK_SAMPLE_COUNT_1_BIT;
    ci.tiling=VK_IMAGE_TILING_OPTIMAL;ci.usage=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
    ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    if(vkCreateImage(s.device,&ci,nullptr,&im.image)!=VK_SUCCESS)return false;
    VkMemoryRequirements mr{};vkGetImageMemoryRequirements(s.device,im.image,&mr);
    if(mr.size>s.image_limits.maxResourceSize)return false;
    uint32_t type=UINT32_MAX;
    for(uint32_t n=0;n<s.memory.memoryTypeCount;++n)
        if((mr.memoryTypeBits&(1u<<n)) && (s.memory.memoryTypes[n].propertyFlags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)){type=n;break;}
    if(type==UINT32_MAX)for(uint32_t n=0;n<s.memory.memoryTypeCount;++n)
        if(mr.memoryTypeBits&(1u<<n)){type=n;break;}
    if(type==UINT32_MAX)return false;
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ai.allocationSize=mr.size;ai.memoryTypeIndex=type;
    if(vkAllocateMemory(s.device,&ai,nullptr,&im.memory)!=VK_SUCCESS ||
       vkBindImageMemory(s.device,im.image,im.memory,0)!=VK_SUCCESS)return false;
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image=im.image;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=ci.format;
    vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
    return vkCreateImageView(s.device,&vi,nullptr,&im.view)==VK_SUCCESS;
}

Output record(const Context &context,VkCommandBuffer command,VkImageView source,
              uint32_t sw,uint32_t sh,uint32_t dw,uint32_t dh,float strength,const char **error) {
    auto fail=[&](const char *why)->Output{if(error)*error=why;return {};};
    if(!context || !command || !source)return fail("invalid FSR input");
    uint32_t constants[16]{};
    float factor=0;
    const auto mode=fsr1_experimental::rcas_factor(strength,factor);
    if(mode==fsr1_experimental::RcasMode::invalid || !fsr1_experimental::easu_constants(sw,sh,dw,dh,constants))
        return fail("unsupported scale or sharpness");
    const auto &limits=context->properties.limits;
    if(dw>limits.maxImageDimension2D || dh>limits.maxImageDimension2D ||
       dw>context->image_limits.maxExtent.width || dh>context->image_limits.maxExtent.height ||
       (uint64_t(dw)+7)/8>limits.maxComputeWorkGroupCount[0] ||
       (uint64_t(dh)+7)/8>limits.maxComputeWorkGroupCount[1])
        return fail("FSR extent exceeds device limits");
    const bool sharpen=mode==fsr1_experimental::RcasMode::dispatch;
    auto frame=std::make_shared<Frame>();frame->context=context;
    if(!make_image(*frame,frame->images[0],dw,dh) ||
       (sharpen && !make_image(*frame,frame->images[1],dw,dh)))
        return fail("FSR image allocation failed");
    VkDescriptorPoolSize ps[2]{{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,sharpen?3u:1u},
                               {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1}};
    VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pi.maxSets=sharpen?2:1;pi.poolSizeCount=2;pi.pPoolSizes=ps;
    if(vkCreateDescriptorPool(context->device,&pi,nullptr,&frame->pool)!=VK_SUCCESS)return fail("FSR descriptor pool failed");
    VkDescriptorSetLayout ls[2]{context->easu_set,context->rcas_set};
    VkDescriptorSet sets[2]{};
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    ai.descriptorPool=frame->pool;ai.descriptorSetCount=sharpen?2:1;ai.pSetLayouts=ls;
    if(vkAllocateDescriptorSets(context->device,&ai,sets)!=VK_SUCCESS)return fail("FSR descriptor allocation failed");
    VkDescriptorImageInfo infos[4]{{VK_NULL_HANDLE,frame->images[0].view,VK_IMAGE_LAYOUT_GENERAL},
        {context->sampler,source,VK_IMAGE_LAYOUT_GENERAL},
        {VK_NULL_HANDLE,frame->images[0].view,VK_IMAGE_LAYOUT_GENERAL},
        {VK_NULL_HANDLE,frame->images[1].view,VK_IMAGE_LAYOUT_GENERAL}};
    VkWriteDescriptorSet writes[4]{};
    for(unsigned n=0;n<(sharpen?4u:2u);++n){
        writes[n].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;writes[n].dstSet=sets[n/2];
        writes[n].dstBinding=n==0?1:n==1?2:n==2?0:1;writes[n].descriptorCount=1;
        writes[n].descriptorType=n==1?VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        writes[n].pImageInfo=&infos[n];
    }
    vkUpdateDescriptorSets(context->device,sharpen?4:2,writes,0,nullptr);
    // Nothing was encoded before all fallible setup succeeded.
    VkImageMemoryBarrier barriers[2]{};
    for(unsigned n=0;n<(sharpen?2u:1u);++n){
        auto &b=barriers[n];b.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        b.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;b.newLayout=VK_IMAGE_LAYOUT_GENERAL;
        b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.image=frame->images[n].image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        b.dstAccessMask=VK_ACCESS_SHADER_WRITE_BIT;
    }
    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,0,nullptr,0,nullptr,sharpen?2:1,barriers);
    vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_COMPUTE,context->easu);
    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_COMPUTE,context->easu_layout,0,1,sets,0,nullptr);
    vkCmdPushConstants(command,context->easu_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(constants),constants);
    vkCmdDispatch(command,(dw+7)/8,(dh+7)/8,1);
    VkMemoryBarrier memory{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    memory.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;memory.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
    if(sharpen){
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&memory,0,nullptr,0,nullptr);
        vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_COMPUTE,context->rcas);
        vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_COMPUTE,context->rcas_layout,0,1,sets+1,0,nullptr);
        vkCmdPushConstants(command,context->rcas_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(factor),&factor);
        vkCmdDispatch(command,(dw+7)/8,(dh+7)/8,1);
    }
    vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,1,&memory,0,nullptr,0,nullptr);
    frame->result=frame->images[sharpen?1:0].view;
    if(error)*error=nullptr;
    return frame;
}

VkImageView view(const Output &output){return output?output->result:VK_NULL_HANDLE;}
}
