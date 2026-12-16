// Standalone synthetic-only comparison; never linked to the game.
#define SYNTHETIC_FORMAT_TRIAL
#include "vulkan_synthetic_test.cpp"
#include "rcas_strength.hpp"

static std::vector<uint8_t> opaque_input(uint32_t w,uint32_t h,int pattern) {
    const auto src=generate(w,h,pattern);
    std::vector<uint8_t> bytes(src.size()*4);
    for(std::size_t i=0;i<src.size();++i) {
        bytes[4*i]=uint8_t(std::lround(src[i].r*255));
        bytes[4*i+1]=uint8_t(std::lround(src[i].g*255));
        bytes[4*i+2]=uint8_t(std::lround(src[i].b*255));
        bytes[4*i+3]=255;
    }
    return bytes;
}
static bool opaque(const std::vector<uint8_t>& pixels) {
    for(std::size_t i=3;i<pixels.size();i+=4) if(pixels[i]!=255) return false;
    return true;
}
static void check_alpha(const std::vector<uint8_t>& src,const std::vector<uint8_t>& out) {
    require(src.size()==out.size(),"bad result length");
    for(std::size_t i=3;i<src.size();i+=4) require(src[i]==out[i],"alpha was not preserved");
}
static uint64_t rgb_difference(const std::vector<uint8_t>& a,const std::vector<uint8_t>& b) {
    require(a.size()==b.size(),"bad comparison length");
    uint64_t sum=0;
    for(std::size_t i=0;i<a.size();++i) if(i%4!=3) sum+=std::abs(int(a[i])-int(b[i]));
    return sum;
}

// Host contract used only by the synthetic test. A real integration has no
// proven scene boundary and does not exist. Nonopaque RCAS is rejected.
class SyntheticHost {
    VulkanTest& vk;
    std::vector<uint8_t> scratch;
public:
    uint32_t dispatches=0;
    explicit SyntheticHost(VulkanTest& gpu):vk(gpu) {}
    const std::vector<uint8_t>& run(const std::vector<uint8_t>& src,
                                    uint32_t w,uint32_t h,float strength,bool rcas) {
        float factor=0;
        require(rcas_strength_factor(strength,factor),"invalid host strength");
        require(w && h && src.size()==std::size_t(w)*h*4,"invalid host image");
        if(strength==0) return src; // same resource: no copy, pipeline or dispatch
        if(rcas) require(opaque(src),"RCAS wrapper requires opaque synthetic input");
        vk.select_comparison_shader(rcas);
        ++dispatches;
        scratch=vk.run_bytes(src.data(),src.size(),w,h,rcas?factor:strength);
        return scratch;
    }
};

int main(int argc,char** argv) {
    try {
        require(argc==3,"usage: rcas_synthetic_trial <baseline-rgba8.spv> <official-rcas-wrapper.spv>");
        VulkanTest vk(read_shader(argv[1]),VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_UNDEFINED,true);
        vk.install_same_format_comparison(read_shader(argv[2]));
        if(!vk.timestamps_available()) { std::cout << "SKIP: no usable timestamps\n"; return 2; }
        vk.set_allocation_logging(false);
        SyntheticHost host(vk);
        const auto src=opaque_input(128,72,2);
        for(bool rcas:{false,true}) {
            const uint32_t before=host.dispatches;
            const auto& result=host.run(src,128,72,0,rcas);
            require(&result==&src && result==src && host.dispatches==before,
                    "zero host path did not reuse original without dispatch");
        }
        std::cout << "PASS zero host bypass: original buffer identity, identical bytes, no dispatch\n";
        float f0=0,f1=0,f2=0,f3=0;
        require(rcas_strength_factor(1,f0) && rcas_strength_factor(.5f,f1) &&
                rcas_strength_factor(.25f,f2) && rcas_strength_factor(.35f,f3),
                "RCAS strength mapping failed");
        require(std::abs(f0-1)<2e-7f && std::abs(f1-.5f)<2e-7f &&
                std::abs(f2-.25f)<2e-7f && std::abs(f3-.35f)<2e-7f,
                "unexpected RCAS constants");
        std::cout << "PASS RCAS slider factors: 1->" << f0 << ", .5->" << f1
                  << ", .25->" << f2 << ", .35->" << f3 << "\n";

        uint64_t changes[3]{};
        const std::array<float,3> levels={.25f,.5f,1.0f};
        for(std::size_t i=0;i<levels.size();++i) {
            const auto& out=host.run(src,128,72,levels[i],true);
            check_alpha(src,out);
            changes[i]=rgb_difference(src,out);
        }
        require(changes[0]>0 && changes[0]<=changes[1] && changes[1]<=changes[2],
                "unexpected synthetic RCAS strength response");
        std::cout << "PASS synthetic strength response RGB code-distance sums="
                  << changes[0] << "," << changes[1] << "," << changes[2] << "\n";

        for(uint8_t v:{uint8_t(0),uint8_t(32),uint8_t(128),uint8_t(255)}) {
            for(const auto dims:std::array<std::array<uint32_t,2>,3>{{{1,1},{1,19},{19,1}}}) {
                std::vector<uint8_t> flat(std::size_t(dims[0])*dims[1]*4,v);
                for(std::size_t i=3;i<flat.size();i+=4) flat[i]=255;
                const auto& out=host.run(flat,dims[0],dims[1],1,true);
                check_alpha(flat,out);
                for(std::size_t i=0;i<out.size();++i) if(i%4!=3)
                    require(std::abs(int(out[i])-int(v))<=1,"flat RCAS output differs by >1 code");
            }
        }
        std::cout << "PASS flat black/white/mid and 1-pixel image boundaries within 1 code\n";

        // A physically padded copy reproduces clamped image-edge neighbors.
        auto edge=opaque_input(3,3,2);
        std::vector<uint8_t> padded(5*5*4);
        for(int y=0;y<5;++y) for(int x=0;x<5;++x) {
            const int sx=std::clamp(x-1,0,2),sy=std::clamp(y-1,0,2);
            for(int k=0;k<4;++k) padded[4*(y*5+x)+k]=edge[4*(sy*3+sx)+k];
        }
        const auto edge_out=host.run(edge,3,3,1,true);
        const auto pad_out=host.run(padded,5,5,1,true);
        for(int k=0;k<4;++k)
            require(edge_out[k]==pad_out[4*(1*5+1)+k],"clamped corner differs from explicit padding");
        std::cout << "PASS image corner matches explicit clamped padding\n";

        // Diagnostic only: passthrough alpha is not alpha-aware sharpening.
        std::vector<uint8_t> a(3*3*4,100);
        for(std::size_t i=3;i<a.size();i+=4) a[i]=255;
        auto set_gray=[&](int pixel,uint8_t v) {
            for(int c=0;c<3;++c) a[4*pixel+c]=v;
        };
        set_gray(3,40); set_gray(5,160); set_gray(7,70); set_gray(1,40);
        a[4*1+3]=0;
        auto b=a;
        b[4*1]=b[4*1+1]=b[4*1+2]=160;
        const uint32_t before=host.dispatches;
        bool rejected=false;
        try { (void)host.run(a,3,3,1,true); } catch(const std::exception&) { rejected=true; }
        require(rejected && before==host.dispatches,"nonopaque RCAS host input not rejected");
        const auto& zero_alpha_result=host.run(a,3,3,0,true);
        require(&zero_alpha_result==&a && before==host.dispatches,"nonopaque zero path not bypassed");
        vk.select_comparison_shader(true);
        const auto diag_a=vk.run_bytes(a.data(),a.size(),3,3,1);
        const auto diag_b=vk.run_bytes(b.data(),b.size(),3,3,1);
        check_alpha(a,diag_a); check_alpha(b,diag_b);
        const int center_delta=std::abs(int(diag_a[4*4])-int(diag_b[4*4]));
        std::cout << "PASS diagnostic passthrough alpha; nonopaque host inputs rejected; "
                  << "hidden-neighbor center RGB change_codes=" << center_delta << "\n";

        vk.set_allocation_logging(true);
        const std::array<std::array<uint32_t,2>,2> sizes={{{960,540},{1600,900}}};
        const std::array<float,2> strengths={.35f,1.0f};
        for(std::size_t n=0;n<sizes.size();++n) {
            const auto w=sizes[n][0],h=sizes[n][1];
            const auto input=opaque_input(w,h,2);
            require(opaque(input),"benchmark input not opaque");
            for(std::size_t s=0;s<strengths.size();++s) {
                require(rcas_strength_factor(strengths[s],f3),"invalid benchmark strength");
                for(int trial=0;trial<2;++trial) {
                    const bool rcas=((n+s+std::size_t(trial))%2)!=0;
                    vk.select_comparison_shader(rcas);
                    std::cout << "algorithm=" << (rcas?"official-RCAS":"synthetic-baseline") << "\n";
                    vk.benchmark_bytes(input.data(),input.size(),w,h,rcas?f3:strengths[s],3,21);
                }
            }
        }
        std::cout << "PASS bounded same-format RCAS comparison\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n"; return 1;
    }
}
