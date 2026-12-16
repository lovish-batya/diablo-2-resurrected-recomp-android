#pragma once
#include <cstring>
// Fixed direct-mapped table: collisions return UNKNOWN, never an invented epoch.
// Kept across arm/close, including when output is disabled; O(1), no allocation.
struct XbgProvenance {
    using U=unsigned long long;
    struct Pool { U address=0,epoch=0;bool live=false; } pools[256];
    U sequence=0,target=0,bytes=0;unsigned events=0,draws=0;bool armed=false;
    static unsigned slot(U a){return unsigned((a>>12)^(a>>24)^(a>>36))&255;}
    U pool(U address,bool live){U e=++sequence;pools[slot(address)]={address,e,live};return e;}
    U epoch(U address)const{const Pool &p=pools[slot(address)];return p.address==address&&p.live?p.epoch:0;}
    void arm(U present){target=present+2;bytes=0;events=0;draws=0;armed=true;
#ifdef XBG_PROVENANCE_WINDOW
        selected=false;shader_selected=false;shader_matched=false;shader_key[0]=0;first=ordinal=0;requested=0;
#endif
    }
    bool window(U present)const{return armed&&target==present+1;}
    static bool fits(U used,U n,U cap){return used<=cap&&n<=cap-used;}
    bool accept(unsigned n){
#ifdef XBG_PROVENANCE_WINDOW
        if(selected){if(events>=2048||!fits(bytes,n,256*1024-256))return false;++events;bytes+=n;return true;}
#endif
        if(events>=2048||!fits(bytes,n,256*1024-128))return false;++events;bytes+=n;return true;
    }
    bool draw(){if(draws>=64)return false;++draws;return true;}
#ifdef XBG_PROVENANCE_WINDOW
    // Ordinals count nonempty backend draw invocations, not GPU completions.
    U first=0,ordinal=0;unsigned requested=0;bool selected=false;
    bool shader_selected=false,shader_matched=false;
    char shader_key[17]{};
    static constexpr U shader_scan_limit=100000;
    enum Selection { BEFORE, RECORD, FINISH, ORDINAL_LIMIT, SCAN_LIMIT };
    static bool valid_shader_key(const char *key){
        if(!key)return false;
        for(unsigned i=0;i<16;++i)
            if(!key[i] || !((key[i]>='0' && key[i]<='9') || (key[i]>='a' && key[i]<='f')))return false;
        return key[16]==0;
    }
    bool arm_window(U present,U start,unsigned count){
        if(!start || !count || count>64 || start>~U(0)-(count-1))return false;
        arm(present);selected=true;first=start;requested=count;return true;
    }
    bool arm_shader_window(U present,const char *key,unsigned count){
        if(!valid_shader_key(key) || !count || count>64)return false;
        arm(present);selected=true;shader_selected=true;requested=count;
        std::memcpy(shader_key,key,sizeof(shader_key));return true;
    }
    Selection select_draw(const char *fragment_key=nullptr){
        if(ordinal==~U(0))return ORDINAL_LIMIT;
        if(shader_selected && !shader_matched && ordinal>=shader_scan_limit)return SCAN_LIMIT;
        ++ordinal;
        if(shader_selected && !shader_matched){
            if(!fragment_key || std::strcmp(shader_key,fragment_key))return BEFORE;
            shader_matched=true;first=ordinal;
        }
        if(ordinal<first)return BEFORE;
        if(draws==requested)return FINISH;
        ++draws;return RECORD;
    }
    bool recording()const{return !selected || (ordinal>=first && draws!=0);}
    bool window_complete(bool normal_end)const{return normal_end && draws==requested;}
#endif
};
