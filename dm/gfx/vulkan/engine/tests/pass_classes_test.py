"""CPU-only tests of production histogram and extracted draw-site wiring."""
import pathlib
import re
import subprocess
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
from texture_cache_regression import balanced

ENGINE = pathlib.Path(__file__).resolve().parents[1]


class PassClassesTest(unittest.TestCase):
    def test_histogram_and_wiring(self):
        source = (ENGINE / "xbg_game.cpp").read_text()
        draw = balanced(source, source.index("void draw(int prim"))
        helper = balanced(source, source.index("void pass_prof_class_draw("))
        begin = balanced(source, source.index("void pass_prof_begin("))
        retire = balanced(source, source.index("void retire_slot("))
        report = balanced(source, source.index("void pass_prof_class_report("))
        commands = balanced(source, source.index("struct Commands "))
        recording = balanced(source, source.index("Slot &recording_slot("))
        self.assertIn("new(std::nothrow) XbgPassClasses", begin)
        self.assertIn("if(pass_prof_classes_enabled)", begin)
        self.assertIn("pass_prof_class_report(s,i)", retire)
        self.assertLess(retire.index("vkWaitForFences("), retire.index("pass_prof_class_report(s,i)"))
        self.assertLess(retire.index("!t[r.q1].available"), retire.index("pass_prof_class_report(s,i)"))
        self.assertIn("if(!r.classes)", report)
        self.assertLess(recording.index("retire_slot(s)"), recording.index("s.prof_recs.clear()"))
        self.assertIn('"/gfx-pass-profile-classes"', source)
        self.assertIn("requested && pass_prof_enabled", source)
        self.assertIn("xbg_pass_classes_marker(io,path.c_str())", source)
        self.assertIn("xbg_pass_classes_marker_status(marker)", source)
        self.assertIn("h.reconcile(expected_draws,expected_verts)", report)
        self.assertIn("sum_overflow=%u buckets_match=%u", report)
        self.assertIn("pass_prof_classes_enabled=false", source)
        self.assertIn("void finish(){if(!draw)", commands)
        call = re.search(r"if\(pass_prof_classes_enabled\)pass_prof_class_draw\([^;]+;", draw)
        self.assertIsNotNone(call)
        self.assertLess(draw.index("xbg_quad_plan("), call.start())
        self.assertLess(draw.index("vkCmdDrawIndexed("), call.start())
        self.assertLess(draw.index("pass_prof_verts+="), call.start())
        self.assertLess(draw.index("if(!count"), call.start())
        self.assertLess(draw.index("if(!expanded)return;"), call.start())
        program = r'''
#include <cassert>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "xbg_pass_classes.h"
#include "xbg_quad.h"
using VkCommandBuffer=unsigned;
struct Shader{std::string key;};
struct State{
    Shader *shader[6]{};
    struct {unsigned dt=0,dw=0,df=0,st=0;} ds;
    struct {unsigned enable=0;} bounds;
    struct {unsigned blend_en=0;} color;
    struct {unsigned mask=0;} mask;
} state;
struct Slot{
    struct Rec{std::unique_ptr<XbgPassClasses> classes;};
    bool prof=false;unsigned cmd=0;int prof_open=-1;
    std::vector<Rec> prof_recs;
} slots[2];
unsigned slot_index=0;
bool pass_prof_classes_enabled=false;
HELPER
struct Indexed{int instances;};
void production_call(int count,uint32_t instances,Indexed *indexed){
    struct {unsigned command;} c{7};
    CALL
}
int main(){
    Shader vs{"0123456789abcdef"},fs{"fedcba9876543210"},other{"aaaaaaaaaaaaaaaa"};
    state.shader[0]=&vs;state.shader[4]=&fs;
    Slot &s=slots[0];s.prof=true;s.cmd=7;s.prof_open=0;s.prof_recs.emplace_back();
    s.prof_recs[0].classes=std::make_unique<XbgPassClasses>();
    auto &h=*s.prof_recs[0].classes;
    production_call(3,2,nullptr);assert(h.draws==0); // default off
    pass_prof_classes_enabled=true;
    Indexed idx{4};production_call(3,99,&idx);production_call(5,2,nullptr);
    assert(h.draws==2 && h.verts==22 && h.size==1 && h.buckets[0].draws==2);
    assert(h.reconciles(2,22) && !h.reconciles(2,23));
    state.ds.dt=1;state.ds.dw=1;state.ds.df=3;state.ds.st=1;
    state.bounds.enable=1;state.color.blend_en=3;state.mask.mask=15;
    state.shader[1]=&other;state.shader[4]=nullptr;
    production_call(2,3,nullptr);
    assert(h.size==2 && h.buckets[1].key.other_stages==2);
    assert(h.buckets[1].key.depth_test==1 && h.buckets[1].key.depth_write==1);
    assert(h.buckets[1].key.depth_func==3 && h.buckets[1].key.stencil==1);
    assert(h.buckets[1].key.depth_bounds==1 && h.buckets[1].key.blend==3);
    assert(h.buckets[1].key.color_mask==15 && std::string(h.buckets[1].key.fs)=="none");
    // Test the production quad expansion and the actual indexed call expression.
    xbg_draw_call src{7,-1,0,8,3,0,0,0},expanded{};
    uint32_t indices[12]{};
    assert(xbg_quad_plan(&src,&expanded,indices,12)==0 && expanded.count==12);
    Indexed quad{expanded.instances};production_call(expanded.count,1,&quad);
    assert(h.verts==64 && h.draws==4);
    state.shader[0]=&vs;vs.key="bad";production_call(2,1,nullptr);
    assert(h.invalid_draws==1 && h.other_draws==1 && h.other_verts==2);
    vs.key="0123456789abcdef";state.shader[4]=&fs;
    for(unsigned n=0;n<40;++n){state.mask.mask=100+n;production_call(1,1,nullptr);}
    assert(h.size==32 && h.class_overflow && h.other_draws==11);
    uint64_t before=h.buckets[0].draws,other_before=h.other_draws;
    state.ds={};state.bounds={};state.color={};state.mask={};state.shader[1]=nullptr;
    production_call(3,1,nullptr);
    assert(h.buckets[0].draws==before+1 && h.other_draws==other_before);
    assert(h.reconciles(46,109));
    auto balanced=h.reconcile(46,109);
    assert(balanced.buckets_match && !balanced.sum_overflow && balanced.reconciled);
    ++h.buckets[0].draws;assert(!h.reconciles(46,109));--h.buckets[0].draws;
    ++h.buckets[0].verts;assert(!h.reconciles(46,109));--h.buckets[0].verts;
    ++h.other_draws;assert(!h.reconciles(46,109));--h.other_draws;
    ++h.other_verts;assert(!h.reconciles(46,109));--h.other_verts;
    assert(h.reconciles(46,109));
    // Invalid slot, mismatched command and absent allocation do not attach data.
    s.prof_open=-1;production_call(1,1,nullptr);assert(h.draws==46);
    s.prof_open=0;s.cmd=8;production_call(1,1,nullptr);assert(h.draws==46);s.cmd=7;
    slot_index=1;slots[1].prof=true;slots[1].cmd=7;slots[1].prof_open=0;
    slots[1].prof_recs.emplace_back();production_call(1,1,nullptr);
    slots[1].prof_recs[0].classes=std::make_unique<XbgPassClasses>();
    production_call(7,2,nullptr);assert(slots[1].prof_recs[0].classes->verts==14);
    slots[1].prof_recs.clear();slots[1].prof_recs.emplace_back();
    slots[1].prof_recs[0].classes=std::make_unique<XbgPassClasses>();
    assert(slots[1].prof_recs[0].classes->draws==0 && h.draws==46);
    XbgPassClasses big;XbgPassClasses::Key k{};
    assert(XbgPassClasses::shader_key(k.vs,nullptr));
    assert(!XbgPassClasses::shader_key(k.fs,"0123456789abcdef0"));
    big.add(k,true,UINT32_MAX,UINT32_MAX);big.add(k,true,UINT32_MAX,UINT32_MAX);
    assert(big.arithmetic_overflow && !big.reconciles(big.draws,big.verts));
    XbgPassClasses wrap;wrap.draws=UINT64_MAX;wrap.add(k,true,0,0);
    assert(wrap.arithmetic_overflow && wrap.draws==0);
    // Even when wrapped bucket sums equal the totals, reconciliation must fail.
    XbgPassClasses sum;sum.size=1;sum.other_draws=UINT64_MAX;sum.buckets[0].draws=1;
    auto draw_over=sum.reconcile(0,0);
    assert(draw_over.sum_overflow && !draw_over.buckets_match && !draw_over.reconciled);
    sum.other_draws=0;sum.buckets[0].draws=0;
    sum.other_verts=UINT64_MAX;sum.buckets[0].verts=1;
    auto vert_over=sum.reconcile(0,0);
    assert(vert_over.sum_overflow && !vert_over.buckets_match && !vert_over.reconciled);
    sum.size=XbgPassClasses::Capacity+1;
    assert(!sum.reconciles(0,0)); // Never read beyond bounded storage.
}
'''.replace("HELPER", helper).replace("CALL", call.group())
        with tempfile.TemporaryDirectory(prefix="gpass-classes-") as directory:
            temp = pathlib.Path(directory)
            cpp, obj, binary = temp / "test.cpp", temp / "quad.o", temp / "test"
            cpp.write_text(program)
            subprocess.run(["clang", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ENGINE), "-c", str(ENGINE / "xbg_quad.c"),
                            "-o", str(obj)], check=True)
            subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ENGINE), str(cpp), str(obj), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    def test_marker_behavior(self):
        with tempfile.TemporaryDirectory(prefix="gpass-marker-") as directory:
            binary = str(pathlib.Path(directory) / "marker_test")
            subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(ENGINE / "tests" / "pass_classes_marker_test.cpp"),
                            "-o", binary], check=True)
            subprocess.run([binary, directory], check=True)

    def test_marker_production_wiring(self):
        source = (ENGINE / "xbg_game.cpp").read_text()
        block = balanced(source, source.index('{std::string path=(cut==std::string::npos?dir:dir.substr(0,cut))+"/gfx-pass-profile-classes"'))
        program = r'''
#include "xbg_pass_classes_marker.h"
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <string>
struct FakeFile {
    using File=int;File file=0;unsigned index=0;
    static int mode;static std::string contents;
    File *open(const char *path){assert(std::string(path)=="root/gfx-pass-profile-classes");return mode==2 || mode==3?nullptr:&file;}
    bool absent(const char *){return mode==2;}
    int get(File *){return index<contents.size()?static_cast<unsigned char>(contents[index++]):EOF;}
    bool error(File *){return mode==4;}
    int close(File *){return mode==5?EOF:0;}
};
int FakeFile::mode=0;std::string FakeFile::contents;
std::string message;
void xbg_logf(const char *fmt,...){
    char text[512];va_list args;va_start(args,fmt);std::vsnprintf(text,sizeof text,fmt,args);va_end(args);message=text;
}
bool pass_prof_enabled=false,pass_prof_classes_enabled=false;
#define XbgComputeMarkerFile FakeFile
void configure(){std::string dir="root/shader";size_t cut=dir.find_last_of('/');BLOCK}
void check(int mode,const char *content,bool profile,const char *status,bool enabled){
    FakeFile::mode=mode;FakeFile::contents=content;pass_prof_enabled=profile;
    pass_prof_classes_enabled=true;message.clear();configure();
    assert(pass_prof_classes_enabled==enabled && message.find(status)!=std::string::npos);
}
int main(){
    check(2,"",true,"marker=absent",false);
    check(0,"1",true,"marker=enabled",true);
    check(0,"1\n",false,"marker=enabled",false);
    check(0,"0",true,"marker=disabled",false);
    check(0,"1x",true,"marker=invalid_content",false);
    check(3,"",true,"marker=open_error",false);
    check(4,"1",true,"marker=read_error",false);
    check(5,"1",true,"marker=close_error",false);
}
'''.replace("BLOCK", block)
        with tempfile.TemporaryDirectory(prefix="gpass-marker-wiring-") as directory:
            path = pathlib.Path(directory)
            cpp, binary = path / "test.cpp", path / "test"
            cpp.write_text(program)
            subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ENGINE), str(cpp), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    unittest.main()
