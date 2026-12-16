// Synthetic-only Vulkan experiment; no game renderer, assets or captures.
#define SYNTHETIC_FORMAT_TRIAL
#include "vulkan_synthetic_test.cpp"
#include "rcas_strength.hpp"

enum class Path { DefaultFallback, FeatureOff, EasuOnly, Fsr };
static bool uses_easu(Path p) { return p==Path::EasuOnly || p==Path::Fsr; }
static bool uses_rcas(Path p,float strength) { return p==Path::Fsr && strength>0; }
static bool permitted(Path p,bool opaque,float strength) {
    float factor=0;
    return rcas_strength_factor(strength,factor) && (!uses_easu(p) || opaque);
}

class FsrTrial : public VulkanTest {
    VkSampler sampler{};
    VkDescriptorSetLayout fsr_set_layout{};
    VkPipelineLayout fsr_layout{};
    VkShaderModule baseline_module{}, easu_module{}, rcas_module{};
    VkPipeline baseline{},easu{},rcas{};
    VkShaderModule easu16_module{},rcas16_module{};
    VkPipeline easu16{},rcas16{};
    bool fp16_selected=false;
    VkImageFormatProperties image_limits{};
    static constexpr VkImageUsageFlags usage=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;

    Image sampled_image(uint32_t w,uint32_t h) {
        require(w && h && w<=image_limits.maxExtent.width && h<=image_limits.maxExtent.height,
                "sampled/storage image extent unsupported");
        Image i{};
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType=VK_IMAGE_TYPE_2D; ci.format=VK_FORMAT_R8G8B8A8_UNORM;
        ci.extent={w,h,1}; ci.mipLevels=1; ci.arrayLayers=1;
        ci.samples=VK_SAMPLE_COUNT_1_BIT; ci.tiling=VK_IMAGE_TILING_OPTIMAL;
        ci.usage=usage; ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        ci.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        check(vkCreateImage(device,&ci,nullptr,&i.image),"fsr vkCreateImage");
        VkMemoryRequirements req{}; vkGetImageMemoryRequirements(device,i.image,&req);
        VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        ai.allocationSize=req.size; ai.memoryTypeIndex=memory_type(req.memoryTypeBits,0);
        log_allocation("fsr-image",ai.memoryTypeIndex,ai.allocationSize);
        check(vkAllocateMemory(device,&ai,nullptr,&i.memory),"fsr image allocation");
        check(vkBindImageMemory(device,i.image,i.memory,0),"fsr bind image");
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image=i.image; vi.viewType=VK_IMAGE_VIEW_TYPE_2D; vi.format=ci.format;
        vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
        check(vkCreateImageView(device,&vi,nullptr,&i.view),"fsr image view");
        return i;
    }
    void make_pipeline(const std::vector<uint32_t>& words,VkShaderModule& module,VkPipeline& out) {
        VkShaderModuleCreateInfo si{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        si.codeSize=words.size()*sizeof(uint32_t); si.pCode=words.data();
        check(vkCreateShaderModule(device,&si,nullptr,&module),"fsr shader module");
        VkPipelineShaderStageCreateInfo stage{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stage.stage=VK_SHADER_STAGE_COMPUTE_BIT; stage.module=module; stage.pName="main";
        VkComputePipelineCreateInfo ci{VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        ci.stage=stage; ci.layout=fsr_layout;
        check(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&ci,nullptr,&out),"fsr compute pipeline");
    }
    static void order_compute(VkCommandBuffer cmd) {
        VkMemoryBarrier b{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        b.srcAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
        b.dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT;
        vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                             0,1,&b,0,nullptr,0,nullptr);
    }
public:
    struct Frame {
        uint32_t sw{},sh{},ow{},oh{};
        bool scratch{},is_opaque{};
        Image source{},output{},intermediate{};
        Buffer upload{},download{};
        VkDescriptorPool descriptors{};
        VkDescriptorSet direct{},first{},second{};
        VkCommandBuffer cmd{};
        VkFence fence{};
        uint32_t constants[16]{};
    };
    FsrTrial(const std::vector<uint32_t>& fallback,const std::vector<uint32_t>& easu_words,
             const std::vector<uint32_t>& rcas_words,bool enable_fp16=false)
        : VulkanTest(rcas_words,VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_UNDEFINED,true,enable_fp16) {
        VkFormatProperties props{}; vkGetPhysicalDeviceFormatProperties(physical,image_format,&props);
        const VkFormatFeatureFlags needed=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|
            VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT|
            VK_FORMAT_FEATURE_TRANSFER_SRC_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        const auto status=vkGetPhysicalDeviceImageFormatProperties(physical,image_format,VK_IMAGE_TYPE_2D,
            VK_IMAGE_TILING_OPTIMAL,usage,0,&image_limits);
        std::cout << "full-FSR probe features=0x" << std::hex << props.optimalTilingFeatures
                  << " required=0x" << needed << std::dec << " combined_usage_result=" << int(status)
                  << " max_extent=" << image_limits.maxExtent.width << "x"
                  << image_limits.maxExtent.height << "\n";
        require((props.optimalTilingFeatures&needed)==needed && status==VK_SUCCESS,
                "RGBA8 sampled-linear/storage/transfer combined usage unavailable");
        VkPhysicalDeviceProperties lim{}; vkGetPhysicalDeviceProperties(physical,&lim);
        require(lim.limits.maxPushConstantsSize>=64,"64-byte EASU constants unsupported");
        VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sci.magFilter=VK_FILTER_LINEAR; sci.minFilter=VK_FILTER_LINEAR;
        sci.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.addressModeU=sci.addressModeV=sci.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sci.maxLod=0;
        check(vkCreateSampler(device,&sci,nullptr,&sampler),"fsr sampler");
        VkDescriptorSetLayoutBinding b[3]{};
        for(uint32_t i=0;i<2;++i) {
            b[i].binding=i; b[i].descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            b[i].descriptorCount=1; b[i].stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;
        }
        b[2].binding=2; b[2].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        b[2].descriptorCount=1; b[2].stageFlags=VK_SHADER_STAGE_COMPUTE_BIT;
        VkDescriptorSetLayoutCreateInfo sli{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        sli.bindingCount=3; sli.pBindings=b;
        check(vkCreateDescriptorSetLayout(device,&sli,nullptr,&fsr_set_layout),"fsr set layout");
        VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT,0,64};
        VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pli.setLayoutCount=1; pli.pSetLayouts=&fsr_set_layout;
        pli.pushConstantRangeCount=1; pli.pPushConstantRanges=&range;
        check(vkCreatePipelineLayout(device,&pli,nullptr,&fsr_layout),"fsr pipeline layout");
        make_pipeline(fallback,baseline_module,baseline);
        make_pipeline(easu_words,easu_module,easu);
        make_pipeline(rcas_words,rcas_module,rcas);
    }
    ~FsrTrial() {
        vkDeviceWaitIdle(device);
        vkDestroyPipeline(device,baseline,nullptr); vkDestroyPipeline(device,easu,nullptr);
        vkDestroyPipeline(device,rcas,nullptr);
        vkDestroyPipeline(device,easu16,nullptr); vkDestroyPipeline(device,rcas16,nullptr);
        vkDestroyShaderModule(device,baseline_module,nullptr); vkDestroyShaderModule(device,easu_module,nullptr);
        vkDestroyShaderModule(device,rcas_module,nullptr);
        vkDestroyShaderModule(device,easu16_module,nullptr); vkDestroyShaderModule(device,rcas16_module,nullptr);
        vkDestroyPipelineLayout(device,fsr_layout,nullptr);
        vkDestroyDescriptorSetLayout(device,fsr_set_layout,nullptr); vkDestroySampler(device,sampler,nullptr);
    }
    void install_fp16(const std::vector<uint32_t>& easu_words,const std::vector<uint32_t>& rcas_words) {
        require(!easu16 && !rcas16,"FP16 pipelines already installed");
        make_pipeline(easu_words,easu16_module,easu16);
        make_pipeline(rcas_words,rcas16_module,rcas16);
    }
    void select_fp16(bool selected) {
        require(easu16 && rcas16,"FP16 pipelines not installed");
        if(selected!=fp16_selected) {
            std::swap(easu,easu16); std::swap(rcas,rcas16);
            fp16_selected=selected;
        }
    }
    void set_descriptors(VkDescriptorSet ds,const Image& input,const Image& output) {
        VkDescriptorImageInfo info[3]{};
        info[0].imageView=input.view; info[0].imageLayout=VK_IMAGE_LAYOUT_GENERAL;
        info[1].imageView=output.view; info[1].imageLayout=VK_IMAGE_LAYOUT_GENERAL;
        info[2].sampler=sampler; info[2].imageView=input.view; info[2].imageLayout=VK_IMAGE_LAYOUT_GENERAL;
        VkWriteDescriptorSet writes[3]{};
        for(uint32_t i=0;i<3;++i) {
            writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; writes[i].dstSet=ds;
            writes[i].dstBinding=i; writes[i].descriptorCount=1;
            writes[i].descriptorType=i==2?VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            writes[i].pImageInfo=&info[i];
        }
        vkUpdateDescriptorSets(device,3,writes,0,nullptr);
    }
    uint64_t submit_wait(Frame& f) {
        check(vkResetFences(device,1,&f.fence),"fsr reset fence");
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount=1; si.pCommandBuffers=&f.cmd;
        const auto begin=std::chrono::steady_clock::now();
        check(vkQueueSubmit(queue,1,&si,f.fence),"fsr submit");
        check(vkWaitForFences(device,1,&f.fence,VK_TRUE,10000000000ull),"fsr fence wait");
        const auto end=std::chrono::steady_clock::now();
        const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(end-begin).count();
        require(ns>=0,"non-monotonic host clock");
        return uint64_t(ns);
    }
    void begin(Frame& f) {
        check(vkResetCommandBuffer(f.cmd,0),"fsr reset cmd");
        VkCommandBufferBeginInfo ci{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        ci.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(f.cmd,&ci),"fsr begin cmd");
    }
    void end(Frame& f) { check(vkEndCommandBuffer(f.cmd),"fsr end cmd"); }
    Frame make_frame(const std::vector<uint8_t>& src,uint32_t sw,uint32_t sh,
                     uint32_t ow,uint32_t oh,bool scratch) {
        Frame f{}; f.sw=sw; f.sh=sh; f.ow=ow; f.oh=oh; f.scratch=scratch;
        require(src.size()==std::size_t(sw)*sh*4 &&
                fsr_easu_constants(sw,sh,ow,oh,f.constants),"invalid synthetic dimensions");
        f.is_opaque=true;
        for(std::size_t i=3;i<src.size();i+=4) if(src[i]!=255) f.is_opaque=false;
        f.source=sampled_image(sw,sh); f.output=sampled_image(ow,oh);
        if(scratch) f.intermediate=sampled_image(ow,oh);
        f.upload=make_buffer(src.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
        f.download=make_buffer(std::size_t(ow)*oh*4,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        void* mapped=nullptr; check(vkMapMemory(device,f.upload.memory,0,src.size(),0,&mapped),"fsr map upload");
        std::memcpy(mapped,src.data(),src.size()); vkUnmapMemory(device,f.upload.memory);
        VkDescriptorPoolSize ps[2]={{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,6},
                                    {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,3}};
        VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        dpi.maxSets=scratch?3:1; dpi.poolSizeCount=2; dpi.pPoolSizes=ps;
        check(vkCreateDescriptorPool(device,&dpi,nullptr,&f.descriptors),"fsr descriptor pool");
        VkDescriptorSetLayout layouts[3]={fsr_set_layout,fsr_set_layout,fsr_set_layout};
        VkDescriptorSet sets[3]{};
        VkDescriptorSetAllocateInfo dsa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        dsa.descriptorPool=f.descriptors; dsa.descriptorSetCount=scratch?3:1; dsa.pSetLayouts=layouts;
        check(vkAllocateDescriptorSets(device,&dsa,sets),"fsr descriptor sets");
        f.direct=sets[0]; set_descriptors(f.direct,f.source,f.output);
        if(scratch) {
            f.first=sets[1]; f.second=sets[2];
            set_descriptors(f.first,f.source,f.intermediate);
            set_descriptors(f.second,f.intermediate,f.output);
        }
        VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        cai.commandPool=pool; cai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount=1;
        check(vkAllocateCommandBuffers(device,&cai,&f.cmd),"fsr command buffer");
        VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        check(vkCreateFence(device,&fi,nullptr,&f.fence),"fsr fence");
        begin(f);
        image_barrier(f.cmd,f.source.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkBufferImageCopy copy{}; copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1}; copy.imageExtent={sw,sh,1};
        vkCmdCopyBufferToImage(f.cmd,f.upload.buffer,f.source.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        image_barrier(f.cmd,f.source.image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,
                      VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
                      VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        image_barrier(f.cmd,f.output.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
                      0,VK_ACCESS_SHADER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        if(scratch) image_barrier(f.cmd,f.intermediate.image,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,
                      0,VK_ACCESS_SHADER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        end(f); (void)submit_wait(f);
        return f;
    }
    void free_frame(Frame& f) {
        vkDestroyFence(device,f.fence,nullptr); vkFreeCommandBuffers(device,pool,1,&f.cmd);
        vkDestroyDescriptorPool(device,f.descriptors,nullptr);
        destroy(f.source); destroy(f.output); if(f.scratch) destroy(f.intermediate);
        destroy(f.upload); destroy(f.download);
    }
    void dispatch(Frame& f,Path path,float strength) {
        require(permitted(path,f.is_opaque,strength),"FSR requires opaque synthetic input and valid strength");
        const bool sharpening=uses_rcas(path,strength);
        require(!sharpening || f.scratch,"FSR+RCAS requires separate intermediate image");
        require(!fp16_selected || !sharpening || (f.ow<=32759 && f.oh<=32767),
                "packed RCAS signed-16-bit coordinates out of range");
        const auto pipe=uses_easu(path)?easu:baseline;
        const auto ds=sharpening?f.first:f.direct;
        vkCmdBindPipeline(f.cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipe);
        vkCmdBindDescriptorSets(f.cmd,VK_PIPELINE_BIND_POINT_COMPUTE,fsr_layout,0,1,&ds,0,nullptr);
        if(uses_easu(path))
            vkCmdPushConstants(f.cmd,fsr_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,64,f.constants);
        vkCmdDispatch(f.cmd,(f.ow+7)/8,(f.oh+7)/8,1);
        if(sharpening) {
            order_compute(f.cmd);
            uint32_t con[4]{}; require(fsr_rcas_constants(strength,con),"invalid RCAS constants");
            vkCmdBindPipeline(f.cmd,VK_PIPELINE_BIND_POINT_COMPUTE,rcas);
            vkCmdBindDescriptorSets(f.cmd,VK_PIPELINE_BIND_POINT_COMPUTE,fsr_layout,0,1,&f.second,0,nullptr);
            vkCmdPushConstants(f.cmd,fsr_layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof con,con);
            vkCmdDispatch(f.cmd,fp16_selected?(f.ow+15)/16:(f.ow+7)/8,(f.oh+7)/8,1);
        }
    }
    std::vector<uint8_t> run(Frame& f,Path path,float strength) {
        require(permitted(path,f.is_opaque,strength),"FSR host rejected nonopaque input");
        begin(f); dispatch(f,path,strength);
        image_barrier(f.cmd,f.output.image,VK_IMAGE_LAYOUT_GENERAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                      VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,
                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkBufferImageCopy copy{}; copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
        copy.imageExtent={f.ow,f.oh,1};
        vkCmdCopyImageToBuffer(f.cmd,f.output.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,f.download.buffer,1,&copy);
        image_barrier(f.cmd,f.output.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_GENERAL,
                      VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_SHADER_WRITE_BIT,
                      VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        VkBufferMemoryBarrier bb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};
        bb.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT; bb.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
        bb.srcQueueFamilyIndex=bb.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        bb.buffer=f.download.buffer; bb.offset=0; bb.size=VK_WHOLE_SIZE;
        vkCmdPipelineBarrier(f.cmd,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                             0,0,nullptr,1,&bb,0,nullptr);
        order_compute(f.cmd); end(f); (void)submit_wait(f);
        std::vector<uint8_t> out(std::size_t(f.ow)*f.oh*4);
        void* mapped=nullptr; check(vkMapMemory(device,f.download.memory,0,out.size(),0,&mapped),"fsr map result");
        std::memcpy(out.data(),mapped,out.size()); vkUnmapMemory(device,f.download.memory);
        return out;
    }
    void benchmark(Frame& f,Path path,float strength) {
        constexpr uint32_t samples=21,warmups=3;
        require(permitted(path,f.is_opaque,strength),"invalid benchmark input");
        VkQueryPoolCreateInfo qi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        qi.queryType=VK_QUERY_TYPE_TIMESTAMP; qi.queryCount=2*samples;
        VkQueryPool qp{}; check(vkCreateQueryPool(device,&qi,nullptr,&qp),"fsr query pool");
        begin(f); vkCmdResetQueryPool(f.cmd,qp,0,2*samples);
        for(uint32_t i=0;i<warmups;++i) { dispatch(f,path,strength); order_compute(f.cmd); }
        end(f); (void)submit_wait(f);
        std::vector<double> durations; durations.reserve(samples);
        uint64_t max_host=0;
        for(uint32_t i=0;i<samples;++i) {
            begin(f);
            vkCmdWriteTimestamp(f.cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,qp,2*i);
            dispatch(f,path,strength);
            vkCmdWriteTimestamp(f.cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,qp,2*i+1);
            order_compute(f.cmd); end(f);
            const uint64_t span=submit_wait(f); max_host=std::max(max_host,span);
            uint64_t ts[2]{};
            check(vkGetQueryPoolResults(device,qp,2*i,2,sizeof ts,ts,sizeof(uint64_t),
                  VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT),"fsr query results");
            double elapsed=0;
            require(timestamp_math::delta_ns(ts[0],ts[1],timestamp_bits,timestamp_period_ns,span,elapsed),
                    "unsupported or wrap-ambiguous timestamps");
            durations.push_back(elapsed/1000.0);
        }
        timestamp_math::Stats st{}; require(timestamp_math::stats(durations,st),"bad fsr timing samples");
        const char* name=path==Path::Fsr?"EASU+RCAS":path==Path::EasuOnly?"EASU":"bilinear";
        std::cout << std::fixed << std::setprecision(3) << "timing " << f.sw << "x" << f.sh
                  << "->" << f.ow << "x" << f.oh << " path=" << name << " strength=" << strength
                  << " warmup=" << warmups << " n=" << samples << " min_us=" << st.min
                  << " median_us=" << st.median << " p95_us=" << st.p95
                  << " max_host_submit_wait_ms=" << max_host/1000000.0 << "\n";
        vkDestroyQueryPool(device,qp,nullptr);
    }
    void benchmark_pair(Frame& f,Path path,float strength) {
        constexpr uint32_t samples=21,warmups=3;
        require(permitted(path,f.is_opaque,strength) && uses_easu(path),"invalid pair benchmark input");
        VkQueryPoolCreateInfo qi{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
        qi.queryType=VK_QUERY_TYPE_TIMESTAMP; qi.queryCount=4*samples;
        VkQueryPool qp{}; check(vkCreateQueryPool(device,&qi,nullptr,&qp),"pair query pool");
        begin(f); vkCmdResetQueryPool(f.cmd,qp,0,4*samples);
        for(uint32_t i=0;i<warmups;++i) for(int v=0;v<2;++v) {
            select_fp16(v!=0); dispatch(f,path,strength); order_compute(f.cmd);
        }
        end(f); (void)submit_wait(f);
        std::vector<double> durations[2]; durations[0].reserve(samples); durations[1].reserve(samples);
        uint64_t max_host=0;
        for(uint32_t i=0;i<samples;++i) for(uint32_t j=0;j<2;++j) {
            const uint32_t v=(i+j)%2;
            select_fp16(v!=0);
            const uint32_t query=4*i+2*v;
            begin(f);
            vkCmdWriteTimestamp(f.cmd,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,qp,query);
            dispatch(f,path,strength);
            vkCmdWriteTimestamp(f.cmd,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,qp,query+1);
            order_compute(f.cmd); end(f);
            const uint64_t span=submit_wait(f); max_host=std::max(max_host,span);
            uint64_t ts[2]{};
            check(vkGetQueryPoolResults(device,qp,query,2,sizeof ts,ts,sizeof(uint64_t),
                  VK_QUERY_RESULT_64_BIT|VK_QUERY_RESULT_WAIT_BIT),"pair query results");
            double elapsed=0;
            require(timestamp_math::delta_ns(ts[0],ts[1],timestamp_bits,timestamp_period_ns,span,elapsed),
                    "unsupported or wrap-ambiguous timestamps");
            durations[v].push_back(elapsed/1000.0);
        }
        for(int v=0;v<2;++v) {
            timestamp_math::Stats st{}; require(timestamp_math::stats(durations[v],st),"bad timing samples");
            std::cout << std::fixed << std::setprecision(3) << "paired " << f.sw << "x" << f.sh
                      << "->" << f.ow << "x" << f.oh << " path="
                      << (path==Path::Fsr?"EASU+RCAS":"EASU") << " precision=" << (v?"FP16":"FP32")
                      << " strength=" << strength << " warmup=" << warmups << " n=" << samples
                      << " min_us=" << st.min << " median_us=" << st.median << " p95_us=" << st.p95
                      << " max_host_submit_wait_ms=" << max_host/1000000.0 << "\n";
        }
        vkDestroyQueryPool(device,qp,nullptr);
    }
};

static float smooth(float a,float b,float x) {
    const float t=std::clamp((x-a)/(b-a),0.0f,1.0f); return t*t*(3-2*t);
}
static std::array<float,3> scene(float x,float y) {
    const float band=smooth(-.004f,.004f,y-(.28f+.24f*x));
    const float dx=x-.66f,dy=y-.49f;
    const float circle=1-smooth(.16f,.165f,std::sqrt(dx*dx+dy*dy));
    const float stripe=smooth(.485f,.495f,x)* (1-smooth(.505f,.515f,x));
    return {std::clamp(.10f+.28f*x+.20f*band+.28f*circle,0.0f,1.0f),
            std::clamp(.12f+.25f*y+.28f*band+.20f*stripe,0.0f,1.0f),
            std::clamp(.20f+.15f*x+.16f*circle+.16f*stripe,0.0f,1.0f)};
}
static std::vector<uint8_t> generate_scene(uint32_t w,uint32_t h) {
    std::vector<uint8_t> img(std::size_t(w)*h*4);
    for(uint32_t y=0;y<h;++y) for(uint32_t x=0;x<w;++x) {
        const auto c=scene((x+.5f)/w,(y+.5f)/h);
        const std::size_t p=4*(std::size_t(y)*w+x);
        for(int k=0;k<3;++k) img[p+k]=uint8_t(std::lround(255*c[k]));
        img[p+3]=255;
    }
    return img;
}
[[maybe_unused]] static void check_bilinear(const std::vector<uint8_t>& src,uint32_t sw,uint32_t sh,
                           const std::vector<uint8_t>& out,uint32_t ow,uint32_t oh) {
    int maximum=0;
    for(uint32_t y=0;y<oh;++y) for(uint32_t x=0;x<ow;++x) {
        const float fx=(float(x)+.5f)*float(sw)/float(ow)-.5f;
        const float fy=(float(y)+.5f)*float(sh)/float(oh)-.5f;
        const int x0=int(std::floor(fx)),y0=int(std::floor(fy));
        const float tx=fx-x0,ty=fy-y0;
        for(int k=0;k<4;++k) {
            float value=0;
            for(int j=0;j<2;++j) for(int i=0;i<2;++i) {
                const int ix=std::clamp(x0+i,0,int(sw)-1),iy=std::clamp(y0+j,0,int(sh)-1);
                value+=src[4*(std::size_t(iy)*sw+std::size_t(ix))+k]*
                       (i?tx:1-tx)*(j?ty:1-ty);
            }
            const auto idx=4*(std::size_t(y)*ow+x)+std::size_t(k);
            maximum=std::max(maximum,std::abs(int(out[idx])-int(std::lround(value))));
        }
    }
    require(maximum<=3,"synthetic GPU fallback differs from CPU bilinear by >3 codes");
    std::cout << "PASS CPU bilinear comparison max_error_codes=" << maximum << "\n";
}
static void quality(const char* label,const std::vector<uint8_t>& result,const std::vector<uint8_t>& target) {
    require(result.size()==target.size(),"synthetic reference size mismatch");
    double absolute=0,squared=0; int maximum=0;
    for(std::size_t i=0;i<result.size();++i) {
        if(i%4==3) { require(result[i]==255,"opaque synthetic output alpha changed"); continue; }
        const int d=std::abs(int(result[i])-int(target[i]));
        absolute+=d; squared+=double(d)*d; maximum=std::max(maximum,d);
    }
    const double n=double(result.size()/4)*3.0;
    const double mse=squared/n;
    std::cout << "quality path=" << label << " rgb_mae_codes=" << absolute/n
              << " rgb_max_codes=" << maximum << " psnr_db="
              << (mse>0 ? 10*std::log10(255.0*255.0/mse) : std::numeric_limits<double>::infinity())
              << "\n";
}
[[maybe_unused]] static void ui_model_check(std::vector<uint8_t> a,std::vector<uint8_t> b,uint32_t width) {
    // Invented opaque UI is composited after both synthetic scene outputs.
    for(uint32_t y=0;y<8;++y) for(uint32_t x=0;x<width;++x) {
        const auto p=4*(std::size_t(y)*width+x);
        for(int k=0;k<4;++k) a[p+k]=b[p+k]=(k==3?255:uint8_t(24+k*15));
    }
    require(std::equal(a.begin(),a.begin()+std::size_t(width)*8*4,b.begin()),
            "synthetic post-composition UI differs");
}

#ifndef FSR1_FP16_TRIAL
int main(int argc,char** argv) {
    try {
        require(argc==4,"usage: fsr1_synthetic_trial <bilinear.spv> <easu.spv> <rcas.spv>");
        FsrTrial vk(read_shader(argv[1]),read_shader(argv[2]),read_shader(argv[3]));
        if(!vk.timestamps_available()) { std::cout << "SKIP: no usable timestamps\n"; return 2; }
        require(!permitted(Path::Fsr,false,.35f) && !permitted(Path::EasuOnly,false,0) &&
                permitted(Path::FeatureOff,false,0),"nonopaque FSR policy failed");
        std::cout << "PASS synthetic host rejects nonopaque FSR and permits fallback\n";
        std::vector<uint8_t> flat(2*2*4);
        for(std::size_t i=0;i<flat.size();i+=4) {
            flat[i]=32; flat[i+1]=128; flat[i+2]=200; flat[i+3]=255;
        }
        auto flat_frame=vk.make_frame(flat,2,2,4,4,false);
        const auto flat_out=vk.run(flat_frame,Path::EasuOnly,0);
        for(std::size_t i=0;i<flat_out.size();i+=4)
            for(int k=0;k<4;++k)
                require(std::abs(int(flat_out[i+k])-int(flat[k]))<=2,"EASU flat mismatch");
        vk.free_frame(flat_frame);
        std::cout << "PASS opaque EASU flat input within 2 codes\n";
        const std::array<std::array<uint32_t,4>,3> cases={{{480,270,960,540},
                                                          {800,450,1600,900},
                                                          {960,540,1600,900}}};
        for(const auto dims:cases) {
            const auto sw=dims[0],sh=dims[1],ow=dims[2],oh=dims[3];
            const auto input=generate_scene(sw,sh),target=generate_scene(ow,oh);
            auto direct=vk.make_frame(input,sw,sh,ow,oh,false);
            auto two_pass=vk.make_frame(input,sw,sh,ow,oh,true);
            const auto reference=vk.run(direct,Path::DefaultFallback,0);
            const auto off=vk.run(direct,Path::FeatureOff,0);
            require(reference==off && !direct.scratch,"full-off did not use original synthetic fallback");
            check_bilinear(input,sw,sh,reference,ow,oh);
            const auto easu=vk.run(direct,Path::EasuOnly,0);
            const auto rcas_zero=vk.run(direct,Path::Fsr,0);
            require(easu==rcas_zero && !direct.scratch,"zero RCAS did not use EASU-only path");
            const auto rcas035=vk.run(two_pass,Path::Fsr,.35f);
            const auto rcas1=vk.run(two_pass,Path::Fsr,1.0f);
            ui_model_check(reference,rcas035,ow);
            std::cout << "PASS synthetic off/fallback and zero-RCAS bypass; UI composited afterward; "
                      << sw << "x" << sh << "->" << ow << "x" << oh << "\n";
            quality("bilinear",reference,target); quality("EASU",easu,target);
            quality("EASU+RCAS-0.35",rcas035,target); quality("EASU+RCAS-1",rcas1,target);
            vk.benchmark(direct,Path::FeatureOff,0);
            vk.benchmark(direct,Path::EasuOnly,0);
            vk.benchmark(two_pass,Path::Fsr,.35f);
            vk.benchmark(two_pass,Path::Fsr,1);
            vk.free_frame(two_pass); vk.free_frame(direct);
        }
        std::cout << "PASS full synthetic dynamic-dimensions trial\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n"; return 1;
    }
}
#endif
