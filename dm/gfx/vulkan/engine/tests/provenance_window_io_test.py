#!/usr/bin/env python3
"""Compile actual provenance functions with CPU stubs and exercise their files."""
import pathlib
import subprocess
import tempfile

engine = pathlib.Path(__file__).resolve().parents[1]
src = (engine / "xbg_game.cpp").read_text()
functions = src[src.index("// All access is under the existing recursive gfx mutex."):
                src.index("uint64_t timing_clock()")]
api = src[src.index('extern "C" int xbg_game_provenance(const char *path)'):
          src.index('extern "C" int xbg_game_capture_frame(')]

prefix = r'''
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>
#include "xbg_provenance.h"
struct { std::atomic<uint64_t> presents{0},submissions{0}; } stats;
std::recursive_mutex mutex;
bool initialized=true,failed=false,timing_active=false;
uint64_t timing_first=0;
struct { FILE *trace=nullptr; } capture;
std::string last_log;
void xbg_logf(const char *fmt,...){char text[256];va_list a;va_start(a,fmt);vsnprintf(text,sizeof(text),fmt,a);va_end(a);last_log=text;}
'''
main = r'''
std::string read_file(const std::string &name){
    std::ifstream in(name,std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in),{});
}
int main(int argc,char **argv){
    assert(argc==2);std::string dir=argv[1],a=dir+"/a",b=dir+"/b",c=dir+"/c",d=dir+"/d",e=dir+"/e",f=dir+"/f",g=dir+"/g",h=dir+"/h",i=dir+"/i",j=dir+"/j",k=dir+"/k",l=dir+"/l",m=dir+"/m",n=dir+"/n";
    assert(xbg_game_provenance_window(nullptr,1,1)==-1);
    assert(xbg_game_provenance_window(a.c_str(),0,1)==-1);
    assert(xbg_game_provenance_window(a.c_str(),UINT64_MAX,2)==-1);
    assert(xbg_game_provenance_window(a.c_str(),3,2)==0);
    assert(xbg_game_provenance_window(b.c_str(),1,1)==-1);
    provenance_draw();assert(provenance.ordinal==0); // target frame not yet open
    stats.presents=1;
    for(unsigned i=0;i<3000;i++)provenance_log("SKIPPED");
    assert(provenance.events==0);
    provenance_draw();provenance_draw();
    provenance_draw();provenance_log("BIND A");
    provenance_draw();provenance_log("BIND B");
    provenance_draw();assert(!provenance_file);
    auto text=read_file(a);
    assert(text.find("DRAW ordinal=3")<text.find("BIND A"));
    assert(text.find("BIND A")<text.find("DRAW ordinal=4"));
    assert(text.find("DRAW ordinal=4")<text.find("BIND B"));
    assert(text.find("SKIPPED")==std::string::npos && text.find("DRAW ordinal=5")==std::string::npos);
    assert(text.find("STOP reason=WINDOW_END events=4 draws=2 frameComplete=0 windowComplete=1")!=std::string::npos);
    assert(xbg_game_provenance_window(a.c_str(),1,1)==-2); // exclusive file
    assert(xbg_game_provenance_window(b.c_str(),3,2)==0);
    stats.presents=2;provenance_draw();provenance_close("END");
    assert(read_file(b).find("frameComplete=0 windowComplete=0")!=std::string::npos);
    assert(xbg_game_provenance_window(c.c_str(),1,64)==0);
    stats.presents=3;provenance_draw();
    for(int i=0;i<2048;i++)provenance_log("EVENT");
    text=read_file(c);
    assert(!provenance_file && text.find("STOP reason=LIMIT events=2048")!=std::string::npos);
    assert(text.find("windowComplete=0")!=std::string::npos && text.size()<=256*1024);
    assert(xbg_game_provenance_window(d.c_str(),1,64)==0);
    stats.presents=4;provenance_draw();std::string large(1800,'x');
    for(int i=0;i<200;i++)provenance_log("%s",large.c_str());
    text=read_file(d);
    assert(!provenance_file && text.find("STOP reason=LIMIT")!=std::string::npos);
    assert(text.find("windowComplete=0")!=std::string::npos && text.size()<=256*1024);
    assert(xbg_game_provenance_window(e.c_str(),1,1)==0);
    stats.presents=5;provenance_draw();assert(!xbg_game_provenance(nullptr));
    assert(read_file(e).find("STOP reason=CLOSE")!=std::string::npos);
    assert(read_file(e).find("windowComplete=0")!=std::string::npos);
    assert(!xbg_game_provenance(f.c_str()));
    stats.presents=6;for(int i=0;i<64;i++)provenance_draw();
    assert(provenance_file && provenance.draws==64);
    provenance_draw();assert(!provenance_file);
    assert(read_file(f).find("STOP reason=DRAW_LIMIT events=64 draws=64")!=std::string::npos);
    constexpr const char *key="0123456789abcdef";
    assert(xbg_game_provenance_shader_window(g.c_str(),"bad",2)==-1);
    assert(xbg_game_provenance_shader_window(g.c_str(),key,2)==0);
    assert(xbg_game_provenance_window(h.c_str(),1,1)==-1);
    provenance_draw(key);assert(provenance.ordinal==0); // target frame not yet open
    stats.presents=7;
    provenance_draw("fedcba9876543210");provenance_log("BEFORE");
    provenance_draw(nullptr);
    provenance_draw(key);provenance_log("BIND MATCH");
    provenance_draw("fedcba9876543210");provenance_log("BIND NEXT");
    provenance_draw(key);
    text=read_file(g);
    assert(text.find("BEFORE")==std::string::npos);
    assert(text.find("DRAW ordinal=3")<text.find("BIND MATCH"));
    assert(text.find("BIND MATCH")<text.find("DRAW ordinal=4"));
    assert(text.find("DRAW ordinal=4")<text.find("BIND NEXT"));
    assert(text.find("DRAW ordinal=5")==std::string::npos);
    assert(text.find("windowComplete=1 first=3 requested=2 observedOrdinal=5 matched=1 searchComplete=1")!=std::string::npos);
    assert(xbg_game_provenance_shader_window(g.c_str(),key,1)==-2);
    assert(xbg_game_provenance_shader_window(h.c_str(),key,1)==0);
    stats.presents=8;provenance_draw(nullptr);provenance_close("END");
    assert(read_file(h).find("windowComplete=0 first=0 requested=1 observedOrdinal=1 matched=0 searchComplete=1")!=std::string::npos);
    assert(xbg_game_provenance_shader_window(i.c_str(),key,2)==0);
    stats.presents=9;provenance_draw(key);provenance_close("END");
    assert(read_file(i).find("windowComplete=0 first=1 requested=2 observedOrdinal=1 matched=1 searchComplete=1")!=std::string::npos);
    assert(xbg_game_provenance_shader_window(j.c_str(),key,1)==0);
    stats.presents=10;for(unsigned n=0;n<100000;n++)provenance_draw(nullptr);
    provenance_draw(key);text=read_file(j);
    assert(!provenance_file && text.find("STOP reason=SCAN_LIMIT")!=std::string::npos);
    assert(text.find("observedOrdinal=100000 matched=0 searchComplete=0")!=std::string::npos);
    assert(xbg_game_provenance_shader_window(k.c_str(),key,2)==0);
    stats.presents=11;provenance_draw(key);
    for(unsigned n=0;n<2048;n++)provenance_log("EVENT");
    text=read_file(k);assert(!provenance_file && text.size()<=256*1024);
    assert(text.find("STOP reason=LIMIT")!=std::string::npos && text.find("windowComplete=0")!=std::string::npos);
    assert(xbg_game_provenance_shader_window(l.c_str(),key,1)==0);
    stats.presents=12;assert(!close(fileno(provenance_file)));provenance_draw(key);
    assert(!provenance_file && last_log.find("reason=IO_FAIL io=FAIL")!=std::string::npos);
    assert(read_file(l).find("STOP ")==std::string::npos);
    assert(xbg_game_provenance_shader_window(m.c_str(),key,1)==0);
    stats.presents=13;for(unsigned x=0;x<100000;x++)provenance_draw(nullptr);
    provenance_close("END");
    assert(read_file(m).find("observedOrdinal=100000 matched=0 searchComplete=1")!=std::string::npos);
    assert(xbg_game_provenance_shader_window(n.c_str(),key,1)==0);
    stats.presents=14;provenance_draw(nullptr);provenance_close("SHUTDOWN");
    assert(read_file(n).find("reason=SHUTDOWN")!=std::string::npos);
    assert(read_file(n).find("matched=0 searchComplete=0")!=std::string::npos);
    std::puts("PASS: actual provenance file, ordering, limits and incomplete reporting");
}
'''

with tempfile.TemporaryDirectory(prefix="xbg-provenance-test-") as directory:
    exe = str(pathlib.Path(directory) / "test")
    subprocess.run(["/usr/bin/clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    "-UNDEBUG", "-DXBG_PROVENANCE_WINDOW=1", "-I", str(engine),
                    "-x", "c++", "-", "-o", exe],
                   input=prefix + functions + api + main, text=True, check=True)
    subprocess.run([exe, directory], check=True)
