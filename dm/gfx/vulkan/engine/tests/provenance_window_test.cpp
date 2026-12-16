// CPU-only tests for the actual provenance selection state; no renderer or GPU.
#include "../xbg_provenance.h"
#include <cassert>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

int main(){
    using P=XbgProvenance;
    const auto max=std::numeric_limits<P::U>::max();
    P p;
    assert(!p.arm_window(5,0,1));
    assert(!p.arm_window(5,1,0));
    assert(!p.arm_window(5,1,65));
    assert(!p.arm_window(5,max,2));
    assert(p.arm_window(5,3,2));
    assert(!p.window(5) && p.window(6) && !p.window(7));
    assert(!p.recording());
    assert(p.select_draw()==P::BEFORE && p.ordinal==1 && p.draws==0);
    assert(p.select_draw()==P::BEFORE && p.ordinal==2 && !p.recording());
    assert(p.select_draw()==P::RECORD && p.ordinal==3 && p.draws==1 && p.recording());
    assert(!p.window_complete(true));
    assert(p.select_draw()==P::RECORD && p.ordinal==4 && p.draws==2);
    assert(p.window_complete(true) && !p.window_complete(false));
    assert(p.select_draw()==P::FINISH && p.ordinal==5 && p.draws==2);

    // A window can end at frame end, but a short/missing window is incomplete.
    assert(p.arm_window(20,1,1));
    assert(p.select_draw()==P::RECORD);
    assert(p.window_complete(true));
    assert(p.arm_window(20,99,1));
    assert(p.select_draw()==P::BEFORE);
    assert(!p.window_complete(true));
    assert(p.arm_window(20,max,1));
    p.ordinal=max-1;
    assert(p.select_draw()==P::RECORD);
    assert(p.select_draw()==P::ORDINAL_LIMIT);
    assert(!p.window_complete(false));

    assert(p.arm_window(1,1,64));
    for(unsigned i=0;i<64;i++)assert(p.select_draw()==P::RECORD);
    assert(p.select_draw()==P::FINISH && p.draws==64);
    for(unsigned i=0;i<2048;i++)assert(p.accept(1));
    assert(!p.accept(1));
    assert(p.arm_window(1,1,1));
    assert(p.accept(256*1024-256));
    assert(!p.accept(1));

    // Shader mode finds the first matching invocation, including ordinal 100000.
    constexpr const char *key="0123456789abcdef";
    assert(!p.arm_shader_window(1,nullptr,1));
    assert(!p.arm_shader_window(1,"0123456789abcdeF",1));
    assert(!p.arm_shader_window(1,"0123",1));
    assert(!p.arm_shader_window(1,"0123456789abcdef0",1));
    assert(!p.arm_shader_window(1,key,0));
    assert(!p.arm_shader_window(1,key,65));
    assert(p.arm_shader_window(1,key,2));
    assert(p.select_draw(nullptr)==P::BEFORE && !p.recording());
    assert(p.select_draw("0123456789abcdee")==P::BEFORE && !p.recording());
    assert(p.select_draw(key)==P::RECORD && p.first==3 && p.shader_matched);
    assert(p.select_draw(nullptr)==P::RECORD && p.draws==2);
    assert(p.select_draw(key)==P::FINISH);
    assert(p.arm_shader_window(1,key,1));
    for(unsigned i=0;i<99999;i++)assert(p.select_draw(nullptr)==P::BEFORE);
    assert(p.select_draw(key)==P::RECORD && p.first==100000);
    assert(p.select_draw(nullptr)==P::FINISH);
    assert(p.arm_shader_window(1,key,1));
    for(unsigned i=0;i<100000;i++)assert(p.select_draw(nullptr)==P::BEFORE);
    assert(p.select_draw(key)==P::SCAN_LIMIT && !p.shader_matched && p.ordinal==100000);
    assert(!p.window_complete(true));

    // Arming the old API resets selection and keeps its 128-byte stop reserve.
    p.arm(30);
    assert(!p.selected && p.draws==0 && p.recording());
    for(unsigned i=0;i<64;i++)assert(p.draw());
    assert(!p.draw());
    assert(p.accept(256*1024-128));
    assert(!p.accept(1));

    // Reproduce the logging gates and the interleaving between draw calls.
    assert(p.arm_window(40,2,2));
    std::vector<std::string> events;
    auto log=[&](const char *s){if(p.window(41) && p.recording() && p.accept(1))events.emplace_back(s);};
    auto draw=[&](){
        auto selection=p.select_draw();
        if(selection==P::RECORD)log("DRAW");
        return selection;
    };
    log("before");assert(draw()==P::BEFORE);log("skipped");
    assert(draw()==P::RECORD);log("bind-a");log("intervening-dispatch");
    assert(draw()==P::RECORD);log("bind-b");
    assert(draw()==P::FINISH);
    assert((events==std::vector<std::string>{"DRAW","bind-a","intervening-dispatch","DRAW","bind-b"}));

    // The reserved window trailer space accommodates even maximum ordinals.
    char tail[512];
    int n=std::snprintf(tail,sizeof(tail),
        "STOP reason=%s events=%u draws=%u frameComplete=0 windowComplete=%u first=%llu requested=%u observedOrdinal=%llu\n",
        "ORDINAL_OVERFLOW",2048u,64u,0u,max,64u,max);
    assert(n>0 && n<=256);
    n=std::snprintf(tail,sizeof(tail),
        "STOP reason=%s events=%u draws=%u frameComplete=0 windowComplete=%u first=%llu requested=%u observedOrdinal=%llu matched=%u searchComplete=%u\n",
        "ORDINAL_OVERFLOW",2048u,64u,0u,max,64u,max,1u,1u);
    assert(n>0 && n<=256);
}
