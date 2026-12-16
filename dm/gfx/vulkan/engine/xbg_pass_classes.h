#pragma once
#include <cstdint>
#include <cstring>

// CPU-only metadata. This deliberately owns no renderer or GPU objects.
// Counts are modulo 2^64; arithmetic overflow is reported separately.
struct XbgPassClasses {
    static constexpr unsigned Capacity = 32;
    struct Key {
        char vs[17]{},fs[17]{};
        uint32_t other_stages=0,depth_test=0,depth_write=0,depth_func=0;
        uint32_t stencil=0,depth_bounds=0,blend=0,color_mask=0;
        bool operator==(const Key &o)const {
            return !std::strcmp(vs,o.vs) && !std::strcmp(fs,o.fs) &&
                other_stages==o.other_stages && depth_test==o.depth_test &&
                depth_write==o.depth_write && depth_func==o.depth_func &&
                stencil==o.stencil && depth_bounds==o.depth_bounds &&
                blend==o.blend && color_mask==o.color_mask;
        }
    };
    struct Bucket {Key key{};uint64_t draws=0,verts=0;};
    Bucket buckets[Capacity]{};
    unsigned size=0;
    uint64_t draws=0,verts=0,other_draws=0,other_verts=0,invalid_draws=0;
    bool class_overflow=false,arithmetic_overflow=false;

    // Engine shader identities are 16 lowercase hex characters. Absence is
    // distinct from an invalid key, which must not merge unrelated classes.
    static bool shader_key(char (&out)[17],const char *s){
        if(!s){std::memcpy(out,"none",5);return true;}
        for(unsigned i=0;i<16;++i){
            char c=s[i];
            if(!c || !((c>='0' && c<='9') || (c>='a' && c<='f')))return false;
            out[i]=c;
        }
        if(s[16])return false;
        out[16]=0;
        return true;
    }
    void add_value(uint64_t &to,uint64_t value){
        if(value>UINT64_MAX-to)arithmetic_overflow=true;
        to+=value;
    }
    void add(const Key &key,bool valid,uint32_t count,uint32_t instances){
        const uint64_t contribution=uint64_t(count)*instances;
        add_value(draws,1);add_value(verts,contribution);
        unsigned i=0;
        if(valid){
            for(;i<size;++i)if(buckets[i].key==key)break;
            if(i==size && size<Capacity){buckets[size].key=key;++size;}
        }
        if(!valid || i==size){
            if(valid)class_overflow=true;else add_value(invalid_draws,1);
            add_value(other_draws,1);add_value(other_verts,contribution);
            return;
        }
        add_value(buckets[i].draws,1);add_value(buckets[i].verts,contribution);
    }
    struct Reconciliation {bool sum_overflow=false,buckets_match=false,reconciled=false;};
    Reconciliation reconcile(uint64_t expected_draws,uint64_t expected_verts)const {
        Reconciliation result;
        if(size>Capacity)return result;
        uint64_t sum_draws=other_draws,sum_verts=other_verts;
        for(unsigned i=0;i<size;++i){
            if(buckets[i].draws>UINT64_MAX-sum_draws || buckets[i].verts>UINT64_MAX-sum_verts){
                result.sum_overflow=true;return result;
            }
            sum_draws+=buckets[i].draws;sum_verts+=buckets[i].verts;
        }
        result.buckets_match=sum_draws==draws && sum_verts==verts;
        result.reconciled=!arithmetic_overflow && result.buckets_match &&
            draws==expected_draws && verts==expected_verts;
        return result;
    }
    bool reconciles(uint64_t expected_draws,uint64_t expected_verts)const {
        return reconcile(expected_draws,expected_verts).reconciled;
    }
};
