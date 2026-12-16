#include "sharpen.hpp"
#include "timestamp_math.hpp"

#include <vulkan/vulkan.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using prototype::Pixel;

static void check(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + " failed: " + std::to_string(result));
}
static void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
static std::vector<uint32_t> read_shader(const char* path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    require(bool(in), "cannot open own synthetic test shader");
    const std::streamoff n = in.tellg();
    require(n >= 20 && n % 4 == 0, "invalid shader length");
    std::vector<uint32_t> words(static_cast<std::size_t>(n) / 4);
    in.seekg(0);
    require(bool(in.read(reinterpret_cast<char*>(words.data()), n)), "cannot read test shader");
    require(words[0] == 0x07230203u, "invalid SPIR-V magic");
    return words;
}

class VulkanTest {
protected:
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    VkCommandPool pool = VK_NULL_HANDLE;
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkShaderModule shader = VK_NULL_HANDLE;
    VkPipeline alternate_pipeline = VK_NULL_HANDLE;
    VkShaderModule alternate_shader = VK_NULL_HANDLE;
    bool comparison_shader_active = false;
    VkPhysicalDeviceMemoryProperties memory{};
    uint32_t family = 0;
    uint32_t timestamp_bits = 0;
    float timestamp_period_ns = 0;
    VkBool32 timestamp_all_compute = VK_FALSE;
    VkFormat image_format = VK_FORMAT_R32G32B32A32_SFLOAT;
    bool report_allocations = false;

    std::size_t pixel_size() const {
        if(image_format==VK_FORMAT_R32G32B32A32_SFLOAT) return sizeof(Pixel);
        if(image_format==VK_FORMAT_R8G8B8A8_UNORM) return 4;
        throw std::runtime_error("unsupported synthetic test format");
    }
    static bool supports_format(VkPhysicalDevice p,VkFormat format, bool log) {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(p,format,&props);
        const VkFormatFeatureFlags needed=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|
            VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        VkImageFormatProperties image_props{};
        const VkResult result=vkGetPhysicalDeviceImageFormatProperties(p,format,VK_IMAGE_TYPE_2D,
            VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|
            VK_IMAGE_USAGE_TRANSFER_DST_BIT,0,&image_props);
        if(log) std::cout << "probe format=" << int(format) << " optimal_features=0x"
            << std::hex << props.optimalTilingFeatures << " required=0x" << needed
            << std::dec << " combined_usage_result=" << int(result)
            << " max_extent=" << image_props.maxExtent.width << "x"
            << image_props.maxExtent.height << "\n";
        return (props.optimalTilingFeatures&needed)==needed && result==VK_SUCCESS;
    }
    const char* format_label() const {
        return image_format==VK_FORMAT_R8G8B8A8_UNORM ? "RGBA8_UNORM" : "RGBA32F";
    }
    void log_allocation(const char* role,uint32_t index,VkDeviceSize bytes) const {
        if(!report_allocations) return;
        const auto flags=memory.memoryTypes[index].propertyFlags;
        std::cout << "allocation format=" << format_label() << " role=" << role
                  << " type=" << index << " heap=" << memory.memoryTypes[index].heapIndex
                  << " flags=0x" << std::hex << flags << std::dec
                  << " device_local=" << bool(flags&VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)
                  << " host_visible=" << bool(flags&VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
                  << " host_coherent=" << bool(flags&VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
                  << " host_cached=" << bool(flags&VK_MEMORY_PROPERTY_HOST_CACHED_BIT)
                  << " allocation_bytes=" << bytes << "\n";
    }

    uint32_t memory_type(uint32_t bits, VkMemoryPropertyFlags flags) const {
        for (uint32_t i=0;i<memory.memoryTypeCount;++i)
            if ((bits & (1u<<i)) && (memory.memoryTypes[i].propertyFlags & flags) == flags)
                return i;
        throw std::runtime_error("required Vulkan memory type unavailable");
    }
    struct Buffer { VkBuffer buffer{}; VkDeviceMemory memory{}; };
    struct Image { VkImage image{}; VkDeviceMemory memory{}; VkImageView view{}; };
    Buffer make_buffer(VkDeviceSize bytes, VkBufferUsageFlags usage) {
        Buffer b{};
        VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        ci.size=bytes; ci.usage=usage; ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateBuffer(device,&ci,nullptr,&b.buffer),"vkCreateBuffer");
        VkMemoryRequirements req{}; vkGetBufferMemoryRequirements(device,b.buffer,&req);
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize=req.size;
        ai.memoryTypeIndex=memory_type(req.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        log_allocation("buffer",ai.memoryTypeIndex,ai.allocationSize);
        check(vkAllocateMemory(device,&ai,nullptr,&b.memory),"buffer vkAllocateMemory");
        check(vkBindBufferMemory(device,b.buffer,b.memory,0),"vkBindBufferMemory");
        return b;
    }
    Image make_image(uint32_t w, uint32_t h) {
        Image i{};
        VkImageFormatProperties limits{};
        check(vkGetPhysicalDeviceImageFormatProperties(physical,image_format,VK_IMAGE_TYPE_2D,
              VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|
              VK_IMAGE_USAGE_TRANSFER_DST_BIT,0,&limits),"image format limits");
        require(w<=limits.maxExtent.width && h<=limits.maxExtent.height,"unsupported image extent");
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType=VK_IMAGE_TYPE_2D; ci.format=image_format;
        ci.extent={w,h,1}; ci.mipLevels=1; ci.arrayLayers=1;
        ci.samples=VK_SAMPLE_COUNT_1_BIT; ci.tiling=VK_IMAGE_TILING_OPTIMAL;
        ci.usage=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|
                 VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE; ci.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        check(vkCreateImage(device,&ci,nullptr,&i.image),"vkCreateImage");
        VkMemoryRequirements req{}; vkGetImageMemoryRequirements(device,i.image,&req);
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize=req.size; ai.memoryTypeIndex=memory_type(req.memoryTypeBits,0);
        log_allocation("image",ai.memoryTypeIndex,ai.allocationSize);
        check(vkAllocateMemory(device,&ai,nullptr,&i.memory),"image vkAllocateMemory");
        check(vkBindImageMemory(device,i.image,i.memory,0),"vkBindImageMemory");
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image=i.image; vi.viewType=VK_IMAGE_VIEW_TYPE_2D; vi.format=ci.format;
        vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        check(vkCreateImageView(device,&vi,nullptr,&i.view),"vkCreateImageView");
        return i;
    }
    void destroy(Buffer& b) {
        vkDestroyBuffer(device,b.buffer,nullptr); vkFreeMemory(device,b.memory,nullptr);
    }
    void destroy(Image& i) {
        vkDestroyImageView(device,i.view,nullptr);
        vkDestroyImage(device,i.image,nullptr); vkFreeMemory(device,i.memory,nullptr);
    }
    static void image_barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout old_layout,
            VkImageLayout new_layout, VkAccessFlags src_access, VkAccessFlags dst_access,
            VkPipelineStageFlags src_stage, VkPipelineStageFlags dst_stage) {
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.srcAccessMask=src_access; b.dstAccessMask=dst_access;
        b.oldLayout=old_layout; b.newLayout=new_layout;
        b.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        b.image=image; b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        vkCmdPipelineBarrier(cmd,src_stage,dst_stage,0,0,nullptr,0,nullptr,1,&b);
    }
public:
    explicit VulkanTest(const std::vector<uint32_t>& words,
                        VkFormat format=VK_FORMAT_R32G32B32A32_SFLOAT,
                        VkFormat also_required=VK_FORMAT_UNDEFINED,
                        bool log_memory=false, bool enable_fp16=false)
        : image_format(format), report_allocations(log_memory) {
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName="scene-sharpen-synthetic-only"; app.apiVersion=VK_API_VERSION_1_1;
        VkInstanceCreateInfo ii{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ii.pApplicationInfo=&app;
        check(vkCreateInstance(&ii,nullptr,&instance),"vkCreateInstance");
        uint32_t count=0; check(vkEnumeratePhysicalDevices(instance,&count,nullptr),"enumerate device count");
        require(count>0,"no Vulkan physical device");
        std::vector<VkPhysicalDevice> devices(count);
        check(vkEnumeratePhysicalDevices(instance,&count,devices.data()),"enumerate devices");
        for (VkPhysicalDevice p:devices) {
            VkPhysicalDeviceProperties props{}; vkGetPhysicalDeviceProperties(p,&props);
            if (props.apiVersion<VK_API_VERSION_1_1) continue;
            const bool format_ok=supports_format(p,image_format,log_memory);
            const bool other_ok=also_required==VK_FORMAT_UNDEFINED ||
                                supports_format(p,also_required,log_memory);
            if (!format_ok || !other_ok) continue;
            uint32_t nf=0; vkGetPhysicalDeviceQueueFamilyProperties(p,&nf,nullptr);
            std::vector<VkQueueFamilyProperties> f(nf); vkGetPhysicalDeviceQueueFamilyProperties(p,&nf,f.data());
            uint32_t selected=nf;
            for(uint32_t j=0;j<nf;++j) if(f[j].queueCount && (f[j].queueFlags&VK_QUEUE_COMPUTE_BIT)) {
                if(selected==nf) selected=j;
                if(f[j].timestampValidBits) { selected=j; break; }
            }
            if(selected<nf) {
                physical=p; family=selected; timestamp_bits=f[selected].timestampValidBits;
                timestamp_period_ns=props.limits.timestampPeriod;
                timestamp_all_compute=props.limits.timestampComputeAndGraphics;
            }
            if(physical) {
                std::cout << "Vulkan device: " << props.deviceName << ", API "
                          << VK_VERSION_MAJOR(props.apiVersion) << "."
                          << VK_VERSION_MINOR(props.apiVersion) << "."
                          << VK_VERSION_PATCH(props.apiVersion) << "\n";
                break;
            }
        }
        require(physical!=VK_NULL_HANDLE,"no Vulkan 1.1 compute device with requested formats' combined optimal storage/transfer support");
        std::cout << "format=" << format_label()
                  << " optimal storage/transfer-src/transfer-dst and combined image usage supported\n";
        vkGetPhysicalDeviceMemoryProperties(physical,&memory);
        float priority=1.0f;
        VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        qi.queueFamilyIndex=family; qi.queueCount=1; qi.pQueuePriorities=&priority;
        VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        di.queueCreateInfoCount=1; di.pQueueCreateInfos=&qi;
        const char* fp16_extension=VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME;
        VkPhysicalDeviceShaderFloat16Int8Features fp16{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES};
        VkPhysicalDeviceFeatures enabled_features{};
        if(enable_fp16) {
            uint32_t count_ext=0;
            check(vkEnumerateDeviceExtensionProperties(physical,nullptr,&count_ext,nullptr),"enumerate device extensions");
            std::vector<VkExtensionProperties> extensions(count_ext);
            check(vkEnumerateDeviceExtensionProperties(physical,nullptr,&count_ext,extensions.data()),
                  "enumerate device extension values");
            bool has_fp16=false;
            for(const auto& e:extensions) if(std::strcmp(e.extensionName,fp16_extension)==0) has_fp16=true;
            require(has_fp16,"VK_KHR_shader_float16_int8 unavailable");
            VkPhysicalDeviceFeatures2 available{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
            available.pNext=&fp16;
            vkGetPhysicalDeviceFeatures2(physical,&available);
            require(fp16.shaderFloat16 && available.features.shaderInt16,"packed FP16 or Int16 arithmetic unavailable");
            fp16.shaderFloat16=VK_TRUE; fp16.shaderInt8=VK_FALSE; fp16.pNext=nullptr;
            enabled_features.shaderInt16=VK_TRUE;
            di.enabledExtensionCount=1; di.ppEnabledExtensionNames=&fp16_extension;
            di.pNext=&fp16; di.pEnabledFeatures=&enabled_features;
            std::cout << "enable extension=VK_KHR_shader_float16_int8 shaderFloat16=1 shaderInt16=1 "
                         "shaderInt8=0 16bit_storage_features=0\n";
        }
        check(vkCreateDevice(physical,&di,nullptr,&device),"vkCreateDevice");
        vkGetDeviceQueue(device,family,0,&queue);
        VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pi.queueFamilyIndex=family; pi.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        check(vkCreateCommandPool(device,&pi,nullptr,&pool),"vkCreateCommandPool");
        std::array<VkDescriptorSetLayoutBinding,2> bindings{};
        for(uint32_t i=0;i<2;++i) {
            bindings[i].binding=i; bindings[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            bindings[i].descriptorCount=1; bindings[i].stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;
        }
        VkDescriptorSetLayoutCreateInfo sli{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        sli.bindingCount=uint32_t(bindings.size()); sli.pBindings=bindings.data();
        check(vkCreateDescriptorSetLayout(device,&sli,nullptr,&set_layout),"vkCreateDescriptorSetLayout");
        VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(float)};
        VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pli.setLayoutCount=1; pli.pSetLayouts=&set_layout; pli.pushConstantRangeCount=1; pli.pPushConstantRanges=&range;
        check(vkCreatePipelineLayout(device,&pli,nullptr,&pipeline_layout),"vkCreatePipelineLayout");
        VkShaderModuleCreateInfo si{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        si.codeSize=words.size()*sizeof(uint32_t); si.pCode=words.data();
        check(vkCreateShaderModule(device,&si,nullptr,&shader),"vkCreateShaderModule");
        VkPipelineShaderStageCreateInfo stage{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stage.stage=VK_SHADER_STAGE_COMPUTE_BIT; stage.module=shader; stage.pName="main";
        VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        ci.stage=stage; ci.layout=pipeline_layout;
        check(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&ci,nullptr,&pipeline),"vkCreateComputePipelines");
    }
    ~VulkanTest() {
        if(device) {
            vkDeviceWaitIdle(device);
            vkDestroyPipeline(device,pipeline,nullptr); vkDestroyShaderModule(device,shader,nullptr);
            vkDestroyPipeline(device,alternate_pipeline,nullptr); vkDestroyShaderModule(device,alternate_shader,nullptr);
            vkDestroyPipelineLayout(device,pipeline_layout,nullptr);
            vkDestroyDescriptorSetLayout(device,set_layout,nullptr);
            vkDestroyCommandPool(device,pool,nullptr); vkDestroyDevice(device,nullptr);
        }
        if(instance) vkDestroyInstance(instance,nullptr);
    }
    void set_allocation_logging(bool enabled) { report_allocations=enabled; }
    // Both pipelines share the same device, queue and layout. All callers wait
    // for their submissions before changing format/pipeline.
    void install_rgba8(const std::vector<uint32_t>& words) {
        require(image_format==VK_FORMAT_R32G32B32A32_SFLOAT && !alternate_pipeline &&
                supports_format(physical,VK_FORMAT_R8G8B8A8_UNORM,false),
                "RGBA8 storage/transfer format unavailable");
        VkShaderModuleCreateInfo si{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        si.codeSize=words.size()*sizeof(uint32_t); si.pCode=words.data();
        check(vkCreateShaderModule(device,&si,nullptr,&alternate_shader),"alternate vkCreateShaderModule");
        VkPipelineShaderStageCreateInfo stage{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stage.stage=VK_SHADER_STAGE_COMPUTE_BIT; stage.module=alternate_shader; stage.pName="main";
        VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        ci.stage=stage; ci.layout=pipeline_layout;
        check(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&ci,nullptr,&alternate_pipeline),
              "alternate vkCreateComputePipelines");
    }
    void select_format(VkFormat format) {
        require(alternate_pipeline && (format==VK_FORMAT_R32G32B32A32_SFLOAT ||
                format==VK_FORMAT_R8G8B8A8_UNORM),"unsupported trial format");
        if(format!=image_format) {
            std::swap(pipeline,alternate_pipeline);
            std::swap(shader,alternate_shader);
            image_format=format;
        }
    }
    // Same-format comparison: both shaders use the same queue and image format.
    void install_same_format_comparison(const std::vector<uint32_t>& words) {
        require(image_format==VK_FORMAT_R8G8B8A8_UNORM && !alternate_pipeline,
                "comparison requires one RGBA8 baseline pipeline");
        VkShaderModuleCreateInfo si{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        si.codeSize=words.size()*sizeof(uint32_t); si.pCode=words.data();
        check(vkCreateShaderModule(device,&si,nullptr,&alternate_shader),"comparison vkCreateShaderModule");
        VkPipelineShaderStageCreateInfo stage{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stage.stage=VK_SHADER_STAGE_COMPUTE_BIT; stage.module=alternate_shader; stage.pName="main";
        VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        ci.stage=stage; ci.layout=pipeline_layout;
        check(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&ci,nullptr,&alternate_pipeline),
              "comparison vkCreateComputePipelines");
    }
    void select_comparison_shader(bool alternate) {
        require(image_format==VK_FORMAT_R8G8B8A8_UNORM && alternate_pipeline,
                "comparison shader unavailable");
        if(alternate!=comparison_shader_active) {
            std::swap(pipeline,alternate_pipeline);
            std::swap(shader,alternate_shader);
            comparison_shader_active=alternate;
        }
    }
    std::vector<uint8_t> run_bytes(const void* src, std::size_t count,
                                    uint32_t w, uint32_t h, float strength) {
        require(w && h && count==std::size_t(w)*h*pixel_size(),"bad synthetic dimensions");
        const VkDeviceSize bytes=count;
        Buffer upload=make_buffer(bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        Buffer download=make_buffer(bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        Image input=make_image(w,h), output=make_image(w,h);
        void* mapped=nullptr;
        check(vkMapMemory(device,upload.memory,0,bytes,0,&mapped),"map upload");
        std::memcpy(mapped,src,static_cast<std::size_t>(bytes));
        vkUnmapMemory(device,upload.memory);
        VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,2};
        VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        dpi.maxSets=1; dpi.poolSizeCount=1; dpi.pPoolSizes=&ps;
        VkDescriptorPool dp{}; check(vkCreateDescriptorPool(device,&dpi,nullptr,&dp),"vkCreateDescriptorPool");
        VkDescriptorSetAllocateInfo dsa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        dsa.descriptorPool=dp; dsa.descriptorSetCount=1; dsa.pSetLayouts=&set_layout;
        VkDescriptorSet ds{}; check(vkAllocateDescriptorSets(device,&dsa,&ds),"vkAllocateDescriptorSets");
        VkDescriptorImageInfo infos[2]{};
        infos[0].imageView=input.view; infos[1].imageView=output.view;
        infos[0].imageLayout=infos[1].imageLayout=VK_IMAGE_LAYOUT_GENERAL;
        VkWriteDescriptorSet writes[2]{};
        for(uint32_t i=0;i<2;++i) {
            writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet=ds; writes[i].dstBinding=i; writes[i].descriptorCount=1;
            writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE; writes[i].pImageInfo=&infos[i];
        }
        vkUpdateDescriptorSets(device,2,writes,0,nullptr);
        VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        cai.commandPool=pool; cai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount=1;
        VkCommandBuffer cmd{}; check(vkAllocateCommandBuffers(device,&cai,&cmd),"vkAllocateCommandBuffers");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(cmd,&begin),"vkBeginCommandBuffer");
        image_barrier(cmd,input.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkBufferImageCopy copy{}; copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        copy.imageExtent={w,h,1};
        vkCmdCopyBufferToImage(cmd,upload.buffer,input.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        image_barrier(cmd,input.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,
                      VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
                      VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        image_barrier(cmd,output.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
                      0,VK_ACCESS_SHADER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
        vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline_layout,0,1,&ds,0,nullptr);
        vkCmdPushConstants(cmd,pipeline_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof strength,&strength);
        vkCmdDispatch(cmd,(w+7)/8,(h+7)/8,1);
        image_barrier(cmd,output.image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                      VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
        vkCmdCopyImageToBuffer(cmd,output.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,download.buffer,1,&copy);
        VkBufferMemoryBarrier bb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
        bb.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; bb.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
        bb.srcQueueFamilyIndex=bb.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        bb.buffer=download.buffer; bb.offset=0; bb.size=bytes;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                             0,0,nullptr,1,&bb,0,nullptr);
        check(vkEndCommandBuffer(cmd),"vkEndCommandBuffer");
        VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkFence fence{};
        check(vkCreateFence(device,&fi,nullptr,&fence),"vkCreateFence");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO}; submit.commandBufferCount=1; submit.pCommandBuffers=&cmd;
        check(vkQueueSubmit(queue,1,&submit,fence),"vkQueueSubmit");
        check(vkWaitForFences(device,1,&fence,VK_TRUE,10000000000ull),"vkWaitForFences");
        std::vector<uint8_t> result(count);
        check(vkMapMemory(device,download.memory,0,bytes,0,&mapped),"map download");
        std::memcpy(result.data(),mapped,static_cast<std::size_t>(bytes));
        vkUnmapMemory(device,download.memory);
        vkDestroyFence(device,fence,nullptr);
        vkFreeCommandBuffers(device,pool,1,&cmd); vkDestroyDescriptorPool(device,dp,nullptr);
        destroy(input); destroy(output); destroy(upload); destroy(download);
        return result;
    }
    std::vector<Pixel> run(const std::vector<Pixel>& src, uint32_t w, uint32_t h, float strength) {
        require(image_format==VK_FORMAT_R32G32B32A32_SFLOAT,"wrong format for float input");
        const auto data=run_bytes(src.data(),src.size()*sizeof(Pixel),w,h,strength);
        std::vector<Pixel> result(src.size());
        std::memcpy(result.data(),data.data(),data.size());
        return result;
    }
    bool timestamps_available() const {
        std::cout << "timestamp queue_family=" << family << " valid_bits=" << timestamp_bits
                  << " period_ns=" << timestamp_period_ns
                  << " all_graphics_compute=" << timestamp_all_compute << "\n";
        return timestamp_bits>0 && timestamp_bits<=64 &&
               std::isfinite(timestamp_period_ns) && timestamp_period_ns>0;
    }
    void benchmark_bytes(const void* src, std::size_t count, uint32_t w, uint32_t h,
                   float strength, uint32_t warmups, uint32_t samples) {
        require(w && h && count==std::size_t(w)*h*pixel_size() && strength>0 &&
                strength<=1 && warmups>0 && samples>0 && samples<=100,
                "invalid synthetic benchmark arguments");
        const VkDeviceSize bytes=count;
        Buffer upload=make_buffer(bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        Image input=make_image(w,h), output=make_image(w,h);
        void* mapped=nullptr;
        check(vkMapMemory(device,upload.memory,0,bytes,0,&mapped),"benchmark map upload");
        std::memcpy(mapped,src,static_cast<std::size_t>(bytes));
        vkUnmapMemory(device,upload.memory);

        VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,2};
        VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        dpi.maxSets=1; dpi.poolSizeCount=1; dpi.pPoolSizes=&ps;
        VkDescriptorPool dp{}; check(vkCreateDescriptorPool(device,&dpi,nullptr,&dp),"benchmark descriptor pool");
        VkDescriptorSetAllocateInfo dsa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        dsa.descriptorPool=dp; dsa.descriptorSetCount=1; dsa.pSetLayouts=&set_layout;
        VkDescriptorSet ds{}; check(vkAllocateDescriptorSets(device,&dsa,&ds),"benchmark descriptor set");
        VkDescriptorImageInfo infos[2]{};
        infos[0].imageView=input.view; infos[1].imageView=output.view;
        infos[0].imageLayout=infos[1].imageLayout=VK_IMAGE_LAYOUT_GENERAL;
        VkWriteDescriptorSet writes[2]{};
        for(uint32_t i=0;i<2;++i) {
            writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet=ds; writes[i].dstBinding=i; writes[i].descriptorCount=1;
            writes[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE; writes[i].pImageInfo=&infos[i];
        }
        vkUpdateDescriptorSets(device,2,writes,0,nullptr);
        VkQueryPoolCreateInfo qpi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        qpi.queryType=VK_QUERY_TYPE_TIMESTAMP; qpi.queryCount=2*samples;
        VkQueryPool qp{}; check(vkCreateQueryPool(device,&qpi,nullptr,&qp),"vkCreateQueryPool");
        VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        cai.commandPool=pool; cai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount=1;
        VkCommandBuffer cmd{}; check(vkAllocateCommandBuffers(device,&cai,&cmd),"benchmark command buffer");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkFence fence{};
        check(vkCreateFence(device,&fi,nullptr,&fence),"benchmark fence");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO}; submit.commandBufferCount=1; submit.pCommandBuffers=&cmd;
        VkMemoryBarrier write_order{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        write_order.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT;
        write_order.dstAccessMask=VK_ACCESS_SHADER_WRITE_BIT;
        auto bind = [&] {
            vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
            vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline_layout,0,1,&ds,0,nullptr);
            vkCmdPushConstants(cmd,pipeline_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof strength,&strength);
        };
        auto order_writes = [&] {
            vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                 0,1,&write_order,0,nullptr,0,nullptr);
        };
        auto submit_and_wait = [&] {
            check(vkResetFences(device,1,&fence),"benchmark reset fence");
            const auto start=std::chrono::steady_clock::now();
            check(vkQueueSubmit(queue,1,&submit,fence),"benchmark submit");
            check(vkWaitForFences(device,1,&fence,VK_TRUE,10000000000ull),"benchmark fence wait");
            const auto stop=std::chrono::steady_clock::now();
            const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(stop-start).count();
            require(ns>=0,"non-monotonic host clock");
            return uint64_t(ns);
        };

        // Upload, transition, reset queries and warm up outside measured submits.
        check(vkBeginCommandBuffer(cmd,&begin),"benchmark setup begin");
        vkCmdResetQueryPool(cmd,qp,0,2*samples);
        image_barrier(cmd,input.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkBufferImageCopy copy{}; copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}; copy.imageExtent={w,h,1};
        vkCmdCopyBufferToImage(cmd,upload.buffer,input.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        image_barrier(cmd,input.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,
                      VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
                      VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        image_barrier(cmd,output.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
                      0,VK_ACCESS_SHADER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        bind();
        for(uint32_t i=0;i<warmups;++i) { vkCmdDispatch(cmd,(w+7)/8,(h+7)/8,1); order_writes(); }
        check(vkEndCommandBuffer(cmd),"benchmark setup end");
        (void)submit_and_wait();
        std::vector<double> durations; durations.reserve(samples);
        uint64_t max_host_span=0;
        for(uint32_t i=0;i<samples;++i) {
            check(vkResetCommandBuffer(cmd,0),"benchmark reset command buffer");
            check(vkBeginCommandBuffer(cmd,&begin),"benchmark begin");
            bind();
            // Separate completed submissions ensure no previous dispatch can
            // inflate a top-of-pipe start. Transfers and barriers are outside.
            vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,qp,2*i);
            vkCmdDispatch(cmd,(w+7)/8,(h+7)/8,1);
            vkCmdWriteTimestamp(cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,qp,2*i+1);
            order_writes();
            check(vkEndCommandBuffer(cmd),"benchmark end");
            const uint64_t host_ns=submit_and_wait();
            max_host_span=std::max(max_host_span,host_ns);
            uint64_t ts[2]{};
            check(vkGetQueryPoolResults(device,qp,2*i,2,sizeof ts,ts,sizeof(uint64_t),
                  VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT),"vkGetQueryPoolResults");
            double elapsed=0;
            require(timestamp_math::delta_ns(ts[0],ts[1],timestamp_bits,
                    timestamp_period_ns,host_ns,elapsed),"unsupported or wrap-ambiguous timestamps");
            durations.push_back(elapsed/1000.0); // microseconds
        }
        timestamp_math::Stats st{};
        require(timestamp_math::stats(durations,st),"invalid timestamp samples");
        std::cout << std::fixed << std::setprecision(3)
                  << "dispatch format=" << format_label() << " " << w << "x" << h << " strength=" << strength
                  << " warmup=" << warmups << " n=" << samples
                  << " min_us=" << st.min << " median_us=" << st.median
                  << " p95_us=" << st.p95 << " max_host_submit_wait_ms=" << max_host_span/1000000.0 << "\n";
        vkDestroyFence(device,fence,nullptr);
        vkFreeCommandBuffers(device,pool,1,&cmd); vkDestroyQueryPool(device,qp,nullptr);
        vkDestroyDescriptorPool(device,dp,nullptr);
        destroy(input); destroy(output); destroy(upload);
    }
    void benchmark(const std::vector<Pixel>& src, uint32_t w, uint32_t h,
                   float strength, uint32_t warmups, uint32_t samples) {
        require(image_format==VK_FORMAT_R32G32B32A32_SFLOAT,"wrong format for float input");
        benchmark_bytes(src.data(),src.size()*sizeof(Pixel),w,h,strength,warmups,samples);
    }
};

[[maybe_unused]] static std::vector<Pixel> generate(uint32_t w,uint32_t h,int pattern) {
    std::vector<Pixel> p(std::size_t(w)*h);
    std::mt19937 gen(74119+w*101+h);
    std::uniform_real_distribution<float> d(0.0f,1.0f);
    for(uint32_t y=0;y<h;++y) for(uint32_t x=0;x<w;++x) {
        Pixel v{};
        if(pattern==0) v={.2f,.5f,.8f,.6f};
        else if(pattern==1) {
            const float edge=(x%4==0)?0.0f:(x%4==1)?.25f:(x%4==2)?.75f:1.0f;
            v={edge,1.0f-edge,float(y%5)*.25f,1.0f};
        } else {
            v={d(gen),d(gen),d(gen),((x+y)%7==0)?0.0f:((x+y)%7==1)?.25f:d(gen)};
        }
        p[std::size_t(y)*w+x]=v;
    }
    return p;
}

#ifndef SYNTHETIC_FORMAT_TRIAL
int main(int argc,char** argv) {
    try {
        static_assert(sizeof(Pixel)==4*sizeof(float),"RGBA pixel must be tightly packed");
        require(argc==2 || (argc==3 && std::string(argv[2])=="--benchmark"),
                "usage: vulkan_synthetic_test <own synthetic shader.spv> [--benchmark]");
        VulkanTest vk(read_shader(argv[1]));
        if(argc==3) {
            if(!vk.timestamps_available()) {
                std::cout << "SKIP: selected compute queue has no usable timestamps\n";
                return 2;
            }
            const std::array<std::array<uint32_t,2>,3> sizes={{{960,540},{1600,900},{1920,1080}}};
            for(const auto& size:sizes) {
                const auto input=generate(size[0],size[1],2);
                for(float s:{.35f,1.0f}) vk.benchmark(input,size[0],size[1],s,3,21);
            }
            std::cout << "PASS: isolated synthetic dispatch timestamp benchmark\n";
            return 0;
        }
        struct Case { uint32_t w,h; int pattern; const char* label; };
        const Case cases[]={{1,1,0,"single-flat"},{1,19,1,"vertical-boundary"},
            {19,1,2,"horizontal-alpha"},{7,5,1,"small-edge"},{13,11,2,"small-color-alpha"},
            {128,72,2,"color-alpha"},{960,540,1,"large-edge"},
            {1280,720,2,"hd-color-alpha"},{1920,1080,1,"full-hd-edge"}};
        const float strengths[]={0.0f,.35f,1.0f};
        constexpr float tolerance=2e-6f;
        uint64_t checked=0, zero_bits=0;
        float maximum=0;
        for(const auto& c:cases) {
            const auto src=generate(c.w,c.h,c.pattern);
            for(float strength:strengths) {
                // Keep the large screen-sized synthetic checks bounded.
                if(c.w>=1280 && strength!=.35f) continue;
                const auto expected=prototype::sharpen(src,c.w,c.h,strength);
                const auto actual=vk.run(src,c.w,c.h,strength);
                float local=0;
                for(std::size_t i=0;i<src.size();++i) {
                    const float e[4]={expected[i].r,expected[i].g,expected[i].b,expected[i].a};
                    const float a[4]={actual[i].r,actual[i].g,actual[i].b,actual[i].a};
                    for(int k=0;k<4;++k) {
                        require(std::isfinite(a[k]),"GPU produced non-finite value");
                        const float difference=std::abs(e[k]-a[k]);
                        local=std::max(local,difference);
                        if(difference>tolerance) throw std::runtime_error(std::string("GPU/CPU mismatch in ")+c.label);
                        if(strength==0 && std::memcmp(&e[k],&a[k],sizeof(float))!=0) ++zero_bits;
                    }
                    require(std::memcmp(&expected[i].a,&actual[i].a,sizeof(float))==0,"GPU alpha mismatch");
                    ++checked;
                }
                maximum=std::max(maximum,local);
                std::cout << c.label << " " << c.w << "x" << c.h << " strength=" << strength
                          << " max_abs=" << local << "\n";
            }
        }
        std::cout << "PASS synthetic GPU/CPU: pixels=" << checked << " tolerance=" << tolerance
                  << " max_abs=" << maximum << " zero_dispatch_bit_mismatches=" << zero_bits << "\n";
        std::cout << "Zero-strength dispatch is a defensive copy, not an original-path bypass.\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n"; return 1;
    }
}
#endif
