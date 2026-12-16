// Standalone synthetic-only trial; never linked to the game.
#define SYNTHETIC_FORMAT_TRIAL
#include "vulkan_synthetic_test.cpp"

static uint8_t encode(float x) {
    require(std::isfinite(x) && x>=0 && x<=1,"invalid normalized synthetic value");
    return static_cast<uint8_t>(std::lround(x*255.0f));
}
static std::vector<uint8_t> pack(const std::vector<Pixel>& src) {
    std::vector<uint8_t> data(src.size()*4);
    for(std::size_t i=0;i<src.size();++i) {
        data[4*i]=encode(src[i].r); data[4*i+1]=encode(src[i].g);
        data[4*i+2]=encode(src[i].b); data[4*i+3]=encode(src[i].a);
    }
    return data;
}
static std::vector<Pixel> unpack(const std::vector<uint8_t>& data) {
    require(data.size()%4==0,"bad packed synthetic pixels");
    std::vector<Pixel> result(data.size()/4);
    for(std::size_t i=0;i<result.size();++i)
        result[i]={data[4*i]/255.0f,data[4*i+1]/255.0f,
                   data[4*i+2]/255.0f,data[4*i+3]/255.0f};
    return result;
}
static std::array<float,4> channels(const Pixel& p) {
    return {p.r,p.g,p.b,p.a};
}

int main(int argc,char** argv) {
    try {
        require(argc==3,"usage: rgba8_synthetic_trial <rgba32f.spv> <rgba8.spv>");
        static_assert(sizeof(Pixel)==4*sizeof(float),"RGBA32F must be tightly packed");
        VulkanTest vk(read_shader(argv[1]),VK_FORMAT_R32G32B32A32_SFLOAT,
                      VK_FORMAT_R8G8B8A8_UNORM,true);
        vk.install_rgba8(read_shader(argv[2]));
        if(!vk.timestamps_available()) {
            std::cout << "SKIP: selected queue has no usable timestamps\n";
            return 2;
        }
        vk.set_allocation_logging(false);
        struct Case { uint32_t w,h; int pattern; const char* label; bool large; };
        const Case cases[]={{1,1,0,"single-flat",false},{1,19,1,"vertical-edge",false},
            {19,1,2,"horizontal-alpha",false},{7,5,1,"edge",false},
            {13,11,2,"color-alpha",false},{128,72,2,"color-alpha",false},
            {960,540,1,"large-edge",true},{1600,900,2,"large-color-alpha",true}};
        uint64_t count=0, one_code=0, nonexact=0, zero_checked=0, hidden_checked=0;
        double quality_sum=0;
        float max_quality=0,max_baseline=0,max_same_input=0,max_alpha_quality=0;
        int max_codes=0;
        for(const auto& c:cases) {
            const auto original=generate(c.w,c.h,c.pattern);
            const auto bytes=pack(original);
            const auto decoded=unpack(bytes);
            for(float strength:{0.0f,.35f,1.0f}) {
                if(c.large && strength!=.35f) continue;
                const auto ref=prototype::sharpen(decoded,c.w,c.h,strength);
                const auto full_ref=prototype::sharpen(original,c.w,c.h,strength);
                vk.select_format(VK_FORMAT_R32G32B32A32_SFLOAT);
                const auto full_gpu=vk.run(decoded,c.w,c.h,strength);
                vk.select_format(VK_FORMAT_R8G8B8A8_UNORM);
                const auto actual=vk.run_bytes(bytes.data(),bytes.size(),c.w,c.h,strength);
                require(actual.size()==bytes.size(),"bad GPU packed result size");
                float local_max=0;
                for(std::size_t p=0;p<original.size();++p) {
                    const auto e=channels(ref[p]), f=channels(full_ref[p]), g=channels(full_gpu[p]);
                    for(int k=0;k<4;++k) {
                        const std::size_t index=4*p+std::size_t(k);
                        const int d=std::abs(int(actual[index])-int(encode(e[k])));
                        max_codes=std::max(max_codes,d);
                        require(d<=1,"RGBA8 GPU differs from quantized CPU by >1 code");
                        if(d) ++nonexact;
                        if(d==1) ++one_code;
                        require(std::isfinite(g[k]),"non-finite baseline GPU output");
                        max_baseline=std::max(max_baseline,std::abs(g[k]-e[k]));
                        require(std::abs(g[k]-e[k])<=2e-6f,"RGBA32F GPU/CPU mismatch");
                        const float q=actual[index]/255.0f;
                        if(k<3) {
                            const float qerr=std::abs(q-f[k]);
                            local_max=std::max(local_max,qerr);
                            max_quality=std::max(max_quality,qerr);
                            max_same_input=std::max(max_same_input,std::abs(q-g[k]));
                            quality_sum+=qerr;
                        } else {
                            require(actual[index]==bytes[index],"RGBA8 alpha changed");
                            require(std::memcmp(&full_gpu[p].a,&decoded[p].a,sizeof(float))==0,
                                    "RGBA32F alpha changed");
                            max_alpha_quality=std::max(max_alpha_quality,std::abs(q-f[k]));
                        }
                        if(strength==0) {
                            require(actual[index]==bytes[index],"RGBA8 zero dispatch changed bytes");
                            require(std::memcmp(&g[k],&e[k],sizeof(float))==0,
                                    "RGBA32F zero dispatch changed bits");
                            ++zero_checked;
                        }
                        if(bytes[4*p+3]==0) {
                            require(actual[index]==bytes[index],"RGBA8 transparent hidden content changed");
                            ++hidden_checked;
                        }
                    }
                    ++count;
                }
                std::cout << "fidelity " << c.label << " " << c.w << "x" << c.h
                          << " strength=" << strength << " max_rgb_vs_unquantized_cpu="
                          << local_max << "\n";
            }
        }
        std::cout << "PASS fidelity pixels=" << count << " max_code_error=" << max_codes
                  << " nonexact_channels=" << nonexact << " one_code_channels=" << one_code
                  << " zero_channels_exact=" << zero_checked << " transparent_channels_exact=" << hidden_checked
                  << " baseline_max_abs=" << max_baseline
                  << " rgba8_max_abs_vs_same_input_float_gpu=" << max_same_input
                  << " rgba8_max_rgb_abs_vs_unquantized_cpu=" << max_quality
                  << " rgba8_mean_rgb_abs_vs_unquantized_cpu=" << quality_sum/(3.0*count)
                  << " rgba8_max_alpha_abs_vs_unquantized_cpu=" << max_alpha_quality << "\n";
        std::cout << "Zero dispatch checks are not a host bypass; real integration must skip the pass.\n";
        vk.set_allocation_logging(true);
        const std::array<std::array<uint32_t,2>,2> sizes={{{960,540},{1600,900}}};
        for(std::size_t n=0;n<sizes.size();++n) {
            const uint32_t w=sizes[n][0],h=sizes[n][1];
            const auto original=generate(w,h,2);
            const auto bytes=pack(original);
            const auto decoded=unpack(bytes); // identical representable input to both formats
            const std::array<float,2> strengths={.35f,1.0f};
            for(std::size_t s=0;s<strengths.size();++s) {
                for(int iteration=0;iteration<2;++iteration) {
                    const bool rgba8=((n+s+std::size_t(iteration))%2)!=0;
                    vk.select_format(rgba8 ? VK_FORMAT_R8G8B8A8_UNORM : VK_FORMAT_R32G32B32A32_SFLOAT);
                    if(rgba8) vk.benchmark_bytes(bytes.data(),bytes.size(),w,h,strengths[s],3,21);
                    else vk.benchmark(decoded,w,h,strengths[s],3,21);
                }
            }
        }
        std::cout << "PASS bounded same-run format trial\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
}
