#define FSR1_FP16_TRIAL
#include "fsr1_synthetic_trial.cpp"

static void compare(const char* label,const std::vector<uint8_t>& a,
                    const std::vector<uint8_t>& b,uint32_t w,uint32_t h) {
    require(a.size()==std::size_t(w)*h*4 && a.size()==b.size(),"bad precision output size");
    uint64_t sum=0,nonzero=0,over1=0,over4=0,edge_sum=0,edge_count=0;
    int maximum=0,edge_max=0;
    for(uint32_t y=0;y<h;++y) for(uint32_t x=0;x<w;++x) {
        const std::size_t i=4*(std::size_t(y)*w+x);
        require(a[i+3]==255 && b[i+3]==255,"opaque FP16/FP32 output alpha mismatch");
        for(int k=0;k<3;++k) {
            const int d=std::abs(int(a[i+k])-int(b[i+k]));
            sum+=d; nonzero+=d>0; over1+=d>1; over4+=d>4; maximum=std::max(maximum,d);
            if(x==0 || y==0 || x+1==w || y+1==h) {
                edge_sum+=d; ++edge_count; edge_max=std::max(edge_max,d);
            }
        }
    }
    const uint64_t n=uint64_t(w)*h*3;
    std::cout << std::setprecision(9) << "difference path=" << label << " rgb_channels=" << n
              << " max_codes=" << maximum << " mean_codes=" << double(sum)/n
              << " nonzero=" << nonzero << " over1=" << over1 << " over4=" << over4
              << " border_max_codes=" << edge_max << " border_mean_codes=" << double(edge_sum)/edge_count
              << "\n";
}

int main(int argc,char** argv) {
    try {
        require(argc==6,"usage: trial <bilinear> <easu32> <rcas32> <easu16> <rcas16>");
        FsrTrial vk(read_shader(argv[1]),read_shader(argv[2]),read_shader(argv[3]),true);
        vk.install_fp16(read_shader(argv[4]),read_shader(argv[5]));
        if(!vk.timestamps_available()) { std::cout << "SKIP: no usable timestamps\n"; return 2; }

        // Verify both modes reject nonopaque input before recording a dispatch.
        auto alpha=generate_scene(3,2); alpha[3]=0;
        auto alpha_frame=vk.make_frame(alpha,3,2,5,4,true);
        for(bool fp16:{false,true}) {
            vk.select_fp16(fp16);
            bool rejected=false;
            try { (void)vk.run(alpha_frame,Path::Fsr,.35f); }
            catch(const std::exception&) { rejected=true; }
            require(rejected,"nonopaque FSR input not rejected");
        }
        vk.free_frame(alpha_frame);
        std::cout << "PASS both precision paths reject nonopaque synthetic input\n";

        std::vector<uint8_t> flat(2*2*4);
        for(std::size_t i=0;i<flat.size();i+=4) { flat[i]=32;flat[i+1]=128;flat[i+2]=200;flat[i+3]=255; }
        auto flat_frame=vk.make_frame(flat,2,2,4,4,true);
        for(bool fp16:{false,true}) {
            vk.select_fp16(fp16);
            for(Path path:{Path::EasuOnly,Path::Fsr}) {
                const auto out=vk.run(flat_frame,path,path==Path::Fsr?.35f:0);
                for(std::size_t i=0;i<out.size();i+=4) for(int k=0;k<4;++k)
                    require(std::abs(int(out[i+k])-int(flat[k]))<=2,"flat precision result differs by >2 codes");
            }
        }
        vk.free_frame(flat_frame);
        std::cout << "PASS opaque flat FP16/FP32 EASU and EASU+RCAS within 2 codes\n";

        const std::array<std::array<uint32_t,4>,3> cases={{{479,269,957,537},
                                                          {800,450,1600,900},
                                                          {960,540,1600,900}}};
        for(const auto dims:cases) {
            const auto sw=dims[0],sh=dims[1],ow=dims[2],oh=dims[3];
            const auto input=generate_scene(sw,sh),target=generate_scene(ow,oh);
            auto direct=vk.make_frame(input,sw,sh,ow,oh,false);
            auto full=vk.make_frame(input,sw,sh,ow,oh,true);
            std::vector<uint8_t> out[2][3];
            for(int v=0;v<2;++v) {
                vk.select_fp16(v!=0);
                out[v][0]=vk.run(direct,Path::EasuOnly,0);
                const auto zero=vk.run(direct,Path::Fsr,0);
                require(out[v][0]==zero && !direct.scratch,"zero RCAS bypass failure");
                out[v][1]=vk.run(full,Path::Fsr,.35f);
                out[v][2]=vk.run(full,Path::Fsr,1.0f);
            }
            std::cout << "PASS same-sized synthetic zero bypass, alpha, partial-tile coverage "
                      << sw << "x" << sh << "->" << ow << "x" << oh << "\n";
            compare("EASU",out[0][0],out[1][0],ow,oh);
            compare("EASU+RCAS-0.35",out[0][1],out[1][1],ow,oh);
            compare("EASU+RCAS-1",out[0][2],out[1][2],ow,oh);
            quality("FP32-EASU+RCAS-0.35",out[0][1],target);
            quality("FP16-EASU+RCAS-0.35",out[1][1],target);
            vk.benchmark_pair(direct,Path::EasuOnly,0);
            vk.benchmark_pair(full,Path::Fsr,.35f);
            vk.benchmark_pair(full,Path::Fsr,1);
            vk.free_frame(full); vk.free_frame(direct);
        }
        std::cout << "PASS bounded interleaved synthetic FP16/FP32 FSR trial\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n"; return 1;
    }
}
