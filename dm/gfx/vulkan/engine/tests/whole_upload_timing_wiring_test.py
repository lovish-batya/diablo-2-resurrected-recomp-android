"""Host-only executed production staging helper and source integration guards."""
import argparse
from pathlib import Path
import subprocess
import tempfile
from texture_cache_regression import balanced

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--compiler", default="clang++")
parser.add_argument("--sanitize", action="store_true")
args = parser.parse_args()
engine = Path(__file__).resolve().parent.parent
source = (engine / "xbg_game.cpp").read_text()
cmake = (engine.parent / "CMakeLists.txt").read_text()
gate = "#if defined(XBG_WHOLE_UPLOAD_DIAGNOSTIC) && !defined(NDEBUG)"
assert "$<$<CONFIG:Debug>:XBG_WHOLE_UPLOAD_DIAGNOSTIC=1>" in cmake
initialize = balanced(source, source.index('extern "C" int xbg_game_initialize('))
assert initialize.index("if(initialized)") < initialize.index(gate)
assert '"/gfx-upload-cpu-timing"' in initialize
assert "whole_upload_timing=XbgWholeUploadTiming{};whole_upload_timing_enabled=false;" in initialize
assert "whole_upload_timing_enabled=marker==XbgComputeMarker::enabled" in initialize
for status in ("invalid", "open_error", "read_error"):
    assert f"case XbgComputeMarker::{status}:" in initialize
assert "xbg_compute_create_marker(upload_marker_file,path.c_str())" in initialize
assert "if(message){if(c->log)c->log(c->userdata,message)" in initialize

upload = balanced(source, source.index("Image &get_image_slow(const tex_t *t,bool upload){"))
assert upload.index("if(upload && !im.uploaded && !im.gpu_written)") < upload.index("upload_prepare_begin")
assert upload.index("if(can_skip&&") < upload.index("upload_prepare_begin")
start = upload.index("upload_prepare_begin=whole_upload_clock()")
end = upload.index("whole_upload_timing.record(")
assert start < upload.index("UpScratch &linear=up_linear") < end
assert start < upload.index("nvn_deswizzle(") < end
assert upload.index("const size_t up_bytes=") < end < upload.index("whole_upload_stream_buffer(")
assert "representation(im.decoded,t->d.format)" in upload
assert "if(whole_upload_timing_enabled){" in upload
assert "}else\n#endif\n        staging=stream_buffer(up_bytes," in upload
assert upload.index("whole_upload_stream_buffer(") < upload.index("copy.bufferOffset+=staging.offset")
assert source.count("whole_upload_stream_buffer(") == 2  # definition and sole whole-upload call
regional = balanced(source, source.index("void copy_texture_buffer("))
ordinary = balanced(source, source.index("Buffer stream_buffer("))
for body in (regional, ordinary):
    assert "whole_upload" not in body
assert "b.flush();return b;" in ordinary
perf = balanced(source, source.index("void perf_frame(){"))
assert perf.index("if(++perf.frames<60)return;") < perf.index("report_whole_upload_timing();")
report = balanced(source, source.index("void report_whole_upload_timing("))
assert "if(!whole_upload_timing_enabled)return;" in report
assert "regional=excluded gpu=0" in report
for forbidden in ("%p", "serial", "vkCmd", "vkWait", "whole_upload_clock"):
    assert forbidden not in report

helper = balanced(source, source.index("Buffer whole_upload_stream_buffer("))
assert helper.index("T::Allocate") < helper.index("evguard::EngineRead")
assert helper.index("if(data && n)") < helper.index("evguard::EngineRead")
assert helper.index("evguard::EngineRead") < helper.index("T::Copy") < helper.index("if(b.coherent)")
assert "else t.invoke(true,rep,T::Flush" in helper
prep = upload[upload.rfind(gate, 0, start):upload.index("        UpScratch &linear=up_linear")]
staging = upload[upload.index("        Buffer staging;"):upload.index("        for(auto &copy:copies)copy.bufferOffset")]

# Execute the actual helper and original helper with synthetic bytes and CPU mocks.
harness = r'''
#include "xbg_whole_upload_timing.h"
#include <cassert>
#include <cstring>
#include <vector>
using std::memcpy;using std::memset;
using T=XbgWholeUploadTiming;
T whole_upload_timing;bool coherent=false,reject_zero=false;unsigned clocks=0,flushes=0,allocs=0,copies=0;
bool whole_upload_timing_enabled=false;
std::vector<int> events;unsigned char storage[96],source_bytes[32];
T::Stamp whole_upload_clock(){++clocks;events.push_back(9);return {0,int64_t(clocks*10),true};}
struct Rejected {};
void need(bool ok,const char *){if(!ok)throw Rejected{};}
void *tracked_memcpy(void *dst,const void *src,size_t n){
    assert(dst && src && n);++copies;return std::memcpy(dst,src,n);
}
struct Buffer {
    void *mapped=storage+16;size_t offset=16,size=0;bool coherent=false;
    void flush(){if(!coherent){++flushes;events.push_back(4);}}
};
struct Arena {Buffer alloc(size_t n){++allocs;events.push_back(1);
    if(reject_zero)need(n && n<=256ull*1024*1024,"Invalid or excessive buffer size");
    Buffer b;b.size=n;b.coherent=coherent;return b;}};
struct Slot {Arena stream;} slot;
Slot &recording_slot(){events.push_back(0);return slot;}
namespace evguard {struct EngineRead {
    EngineRead(const void *,size_t){events.push_back(2);}
    ~EngineRead(){events.push_back(3);}
};}
#define memcpy tracked_memcpy
'''
# Keep the rejection model tied to the exact production allocation precondition.
arena_alloc = balanced(source, source.index("    Buffer alloc(size_t n){"))
assert 'need(n && n<=256ull*1024*1024,"Invalid or excessive buffer size");' in arena_alloc
harness += ordinary + "\n" + helper
harness += r'''
#undef memcpy
Buffer whole_gate(bool enabled,bool decoded,unsigned format,size_t n=32,const void *data=source_bytes){
    whole_upload_timing_enabled=enabled;
    struct {bool decoded;} im{decoded};
    struct Texture {struct {unsigned format;} d;} tex{{format}};
    auto *t=&tex;
'''
harness += prep
harness += r'''
    struct Scratch {
        const void *p;size_t n;
        const void *data(){return p;}size_t size(){return n;}
    } linear{data,n};
    unsigned char *out_base=nullptr;const size_t up_bytes=linear.size();
'''
harness += staging
harness += r'''
    assert(staging.offset==16 && staging.size==n);return staging;
}
'''
harness += r'''
int main(){
    unsigned char src[32];std::memset(src,0x5a,sizeof src);
    for(bool c:{false,true}){
        coherent=c;events.clear();clocks=flushes=allocs=0;whole_upload_timing=T{};
        std::memset(storage,0xcc,sizeof storage);
        auto b=whole_upload_stream_buffer(32,src,T::NativeBC);
        assert(b.offset==16 && b.size==32 && b.mapped==storage+16);
        assert(!std::memcmp(src,storage+16,32));
        assert(storage[15]==0xcc && storage[48]==0xcc); // preserve surrounding allocation
        assert(allocs==1 && flushes==unsigned(!c) && clocks==(c?4u:6u));
        assert((events==(c?std::vector<int>{9,0,1,9,2,9,9,3}:
                              std::vector<int>{9,0,1,9,2,9,9,3,9,4,9})));
        assert(whole_upload_timing.cells[0][T::Allocate].bytes==32);
        assert(whole_upload_timing.cells[0][T::Copy].bytes==32);
        assert(whole_upload_timing.cells[0][T::Flush].calls==unsigned(!c));
        assert(whole_upload_timing.coherent_skips[0]==unsigned(c));
        assert(!whole_upload_timing.cells[1][T::Copy].calls);
        // Disabled/unrelated path remains the original helper: zero timing reads/updates.
        events.clear();clocks=flushes=allocs=0;whole_upload_timing=T{};
        b=stream_buffer(32,src,32,false);
        assert(!clocks && allocs==1 && flushes==unsigned(!c));
        assert((events==(c?std::vector<int>{0,1,2,3}:std::vector<int>{0,1,2,3,4})));
        assert(!whole_upload_timing.cells[0][T::Allocate].calls);
        assert(!whole_upload_timing.coherent_skips[0] && !whole_upload_timing.overflow);
    }
    // Execute the production whole-call gating and prepare accounting too.
    for(bool enabled:{false,true})for(bool decoded:{false,true})for(bool c:{false,true}){
        coherent=c;clocks=flushes=allocs=0;events.clear();whole_upload_timing=T{};
        whole_gate(enabled,decoded,0x41);
        assert(clocks==(enabled?(c?6u:8u):0u));
        assert(allocs==1 && flushes==unsigned(!c));
        for(unsigned r=0;r<T::RepresentationCount;r++){
            bool selected=enabled && r==unsigned(decoded?T::Other:T::NativeBC);
            assert(whole_upload_timing.cells[r][T::Prepare].calls==unsigned(selected));
            assert(whole_upload_timing.cells[r][T::Prepare].bytes==(selected?32u:0u));
            assert(whole_upload_timing.cells[r][T::Allocate].calls==unsigned(selected));
            assert(whole_upload_timing.cells[r][T::Copy].calls==unsigned(selected));
            assert(whole_upload_timing.cells[r][T::Flush].calls==unsigned(selected && !c));
            assert(whole_upload_timing.coherent_skips[r]==unsigned(selected && c));
        }
    }
    // Compare null/zero inputs through the actual enabled/disabled call-site
    // gate. A permissive allocator proves no guard or even zero-byte memcpy
    // occurs; the rejecting model preserves the production n=0 failure order.
    for(bool rejects:{false,true})for(bool null_data:{false,true})
    for(size_t n:{size_t(0),size_t(32)})for(bool c:{false,true})for(bool decoded:{false,true}){
        std::vector<int> original_events;
        std::vector<unsigned char> original_storage;
        for(bool enabled:{false,true}){
            reject_zero=rejects;coherent=c;events.clear();
            clocks=flushes=allocs=copies=0;whole_upload_timing=T{};
            std::memset(storage,0xcc,sizeof storage);
            bool rejected=false;
            try{
                auto b=whole_gate(enabled,decoded,0x41,n,null_data?nullptr:source_bytes);
                assert(b.mapped==storage+16 && b.coherent==c);
            }catch(const Rejected &){rejected=true;}
            bool fails=rejects && !n,copy_expected=!fails && !null_data && n;
            assert(rejected==fails && allocs==1);
            assert(copies==unsigned(copy_expected));
            assert(flushes==unsigned(!fails && !c));
            assert(clocks==(enabled?(fails?3u:(copy_expected?6u:4u)+(c?0u:2u)):0u));
            std::vector<int> operation_events;
            for(int event:events)if(event!=9)operation_events.push_back(event);
            std::vector<unsigned char> contents(storage,storage+sizeof storage);
            if(!enabled){original_events=operation_events;original_storage=contents;}
            else{assert(operation_events==original_events);assert(contents==original_storage);}
            for(unsigned r=0;r<T::RepresentationCount;r++){
                bool selected=enabled && r==unsigned(decoded?T::Other:T::NativeBC);
                const auto &p=whole_upload_timing.cells[r][T::Prepare];
                const auto &a=whole_upload_timing.cells[r][T::Allocate];
                const auto &m=whole_upload_timing.cells[r][T::Copy];
                const auto &f=whole_upload_timing.cells[r][T::Flush];
                assert(p.calls==unsigned(selected) && p.bytes==(selected?n:0));
                assert(a.calls==unsigned(selected && !fails) && a.bytes==(selected && !fails?n:0));
                assert(m.calls==unsigned(selected && copy_expected) && m.bytes==(selected && copy_expected?n:0));
                assert(f.calls==unsigned(selected && !fails && !c));
                assert(whole_upload_timing.coherent_skips[r]==unsigned(selected && !fails && c));
            }
        }
    }
}
'''
with tempfile.TemporaryDirectory(prefix="xbg-whole-upload-") as directory:
    cpp = Path(directory) / "helper.cpp"
    exe = Path(directory) / "helper"
    cpp.write_text(harness)
    flags = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"] if args.sanitize else []
    subprocess.run([args.compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    "-UNDEBUG", "-DXBG_WHOLE_UPLOAD_DIAGNOSTIC=1", *flags,
                    "-I", str(engine), str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("PASS whole-upload wiring and executed staging helper; CPU mocks only, no Vulkan/device")
