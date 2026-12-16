#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

// Testprobe-only syntactic proof: all reachable returns of a single fragment
// entry point store every component of location 0. This proves neither the
// values stored nor the initialization of any source read by the shader.
// Unsupported instructions, pointer forms, function calls and loops fail.
inline bool xbg_fsr_definite_output(const uint32_t *w,size_t n) {
    if(!w || n<5 || w[0]!=0x07230203u || w[3]<2 || w[3]>1048576 || n>4194304)return false;
    const uint32_t bound=w[3],bad=std::numeric_limits<uint32_t>::max();
    struct Id {uint32_t type=0,a=0,b=0,root=0,component=bad,location=bad,constant=bad,storage=bad; bool pointer=false;};
    struct Block {uint32_t label=0,mask=0;std::vector<uint32_t> next;bool terminal=false,ret=false;};
    std::vector<Id> ids(bound);std::vector<uint8_t> defined(bound);std::vector<Block> blocks;
    uint32_t entry=0,output=0,fn=0;unsigned entries=0,functions=0;
    bool inside=false,finished=false,memory_model=false;Block *block=nullptr;
    std::vector<uint32_t> entry_interfaces;
    std::vector<std::pair<uint32_t,uint32_t>> output_decorations;
    auto valid=[&](uint32_t id){return id && id<bound;};
    auto pure=[](uint32_t op){
        return (op>=77 && op<=83) || (op>=86 && op<=98) || (op>=100 && op<=107) ||
            (op>=109 && op<=116) || (op>=118 && op<=119) || op==124 ||
            (op>=126 && op<=152) || (op>=154 && op<=191) || (op>=194 && op<=205) ||
            (op>=207 && op<=215) || op==245;
    };
    for(size_t off=5;off<n;) {
        uint32_t count=w[off]>>16,op=w[off]&0xffff;
        if(!count || count>n-off)return false;
        const uint32_t *p=w+off;
        uint32_t result=0;bool has_result=false;
        if(!inside && !finished){
            if((op>=19 && op<=33) || op==7 || op==11){if(count<2)return false;result=p[1];has_result=true;}
            else if((op>=41 && op<=46) || op==59 || op==54){if(count<3)return false;result=p[2];has_result=true;}
        }else if(inside){
            if(op==248){if(count<2)return false;result=p[1];has_result=true;}
            else if(op==59 || op==65 || op==66 || op==61 || pure(op)){
                if(count<3)return false;result=p[2];has_result=true;
            }
        }
        if(has_result){if(!valid(result) || defined[result])return false;defined[result]=1;}
        if(!inside && !finished) {
            if(op==54) {
                if(count!=5 || !valid(p[2]) || ++functions!=1 || p[2]!=entry)return false;
                fn=p[2];inside=true;
            } else if(op==15) {
                if(count<4 || p[1]!=4 || !valid(p[2]) || ++entries!=1)return false;
                entry=p[2];bool nul=false;uint32_t after=count;
                for(uint32_t i=3;i<count && !nul;i++)
                    for(unsigned j=0;j<4;j++)if(((p[i]>>(j*8))&255)==0){nul=true;after=i+1;break;}
                if(!nul)return false;
                entry_interfaces.assign(p+after,p+count);
            } else if(op==14) {
                if(count!=3 || p[1]!=0 || memory_model)return false; // Logical addressing only.
                memory_model=true;
            } else if(op==71) {
                if(count<3 || !valid(p[1]))return false;
                output_decorations.push_back({p[1],p[2]});
                if(p[2]==30){if(count!=4 || ids[p[1]].location!=bad)return false;ids[p[1]].location=p[3];}
            } else if(op==21) {
                if(count!=4 || !valid(p[1]))return false;ids[p[1]].type=op;ids[p[1]].a=p[2];
            } else if(op==22) {
                if(count!=3 || !valid(p[1]))return false;ids[p[1]].type=op;ids[p[1]].a=p[2];
            } else if(op==23 || op==32) {
                if(count!=4 || !valid(p[1]) || (op==23 && !valid(p[2])))return false;
                ids[p[1]].type=op;ids[p[1]].a=p[2];ids[p[1]].b=p[3];ids[p[1]].pointer=op==32;
            } else if(op==43) {
                if(count!=4 || !valid(p[1]) || !valid(p[2]))return false;
                if(ids[p[1]].type==21 && ids[p[1]].a==32)ids[p[2]].constant=p[3];
            } else if(op==59) {
                if(count<4 || count>5 || !valid(p[1]) || !valid(p[2]) || !ids[p[1]].pointer)return false;
                ids[p[2]].root=p[2];ids[p[2]].type=p[1];ids[p[2]].storage=p[3];
                if(p[3]==3){if(output || count!=4 || ids[p[2]].location!=0)return false;output=p[2];}
            } else if(!(op==2 || op==3 || op==4 || op==5 || op==6 || op==7 || op==8 ||
                        op==10 || op==11 || op==16 || op==17 || op==72 ||
                        (op>=19 && op<=21) || (op>=24 && op<=31) || op==33 ||
                        op==41 || op==42 || op==44 || op==46 || op==317))return false;
        } else if(inside) {
            if(op==56) {
                if(count!=1 || !block || !block->terminal || fn!=entry)return false;
                inside=false;finished=true;
            } else if(op==248) {
                if(count!=2 || !valid(p[1]) || blocks.size()>=1024 || (block && !block->terminal))return false;
                for(const auto &b:blocks)if(b.label==p[1])return false;
                blocks.push_back({});block=&blocks.back();block->label=p[1];
            } else {
                if(!block || block->terminal)return false;
                if(op==59) {
                    if(count<4 || count>5 || !valid(p[1]) || !valid(p[2]) ||
                       !ids[p[1]].pointer || p[3]!=7)return false;
                    ids[p[2]].type=p[1];ids[p[2]].root=p[2];ids[p[2]].storage=7;
                } else if(op==65 || op==66) {
                    if(count<5 || !valid(p[1]) || !valid(p[2]) || !valid(p[3]) ||
                       !ids[p[1]].pointer || !ids[p[3]].root)return false;
                    auto &dst=ids[p[2]];const auto &src=ids[p[3]];
                    if(ids[p[1]].a!=src.storage)return false;
                    dst.type=p[1];dst.root=src.root;dst.storage=src.storage;dst.component=src.component;
                    if(dst.root==output){
                        if(count!=5 || dst.component!=bad || !valid(p[4]) || ids[p[4]].constant>3)return false;
                        dst.component=ids[p[4]].constant;
                    }
                } else if(op==83 && count==4 && valid(p[1]) && ids[p[1]].pointer) {
                    if(!valid(p[2]) || !valid(p[3]) || !ids[p[3]].root || ids[p[3]].type!=p[1])return false;
                    ids[p[2]]=ids[p[3]];ids[p[2]].type=p[1];
                } else if(op==62) {
                    if(count!=3 || !valid(p[1]) || !valid(p[2]) || !defined[p[2]] || !ids[p[1]].root)return false;
                    const auto &ptr=ids[p[1]];
                    if(ptr.root==output)block->mask|=ptr.component==bad?15u:1u<<ptr.component;
                    else if(ptr.storage!=7)return false;
                } else if(op==61 || pure(op)) {
                    if(count<4 || !valid(p[1]) || !valid(p[2]) || ids[p[1]].pointer)return false;
                } else if(op==247) {
                    if(count!=3 || !valid(p[1]))return false;
                } else if(op==249 || op==250) {
                    if((op==249 && count!=2) || (op==250 && count!=4 && count!=6))return false;
                    uint32_t first=op==249?1:2;
                    if(!valid(p[first]) || (op==250 && !valid(p[first+1])))return false;
                    block->next.push_back(p[first]);if(op==250)block->next.push_back(p[first+1]);
                    block->terminal=true;
                } else if(op==253) {
                    if(count!=1)return false;block->terminal=block->ret=true;
                } else return false; // Includes calls, discard, termination, loops and unknowns.
            }
        } else return false;
        off+=count;
    }
    if(inside || !finished || !memory_model || entries!=1 || !output || blocks.empty() ||
       std::find(entry_interfaces.begin(),entry_interfaces.end(),output)==entry_interfaces.end())return false;
    for(auto d:output_decorations)if(d.first==output && d.second!=30 && d.second!=0)return false;
    uint32_t ptr=ids[output].type;
    if(!valid(ptr) || ids[ptr].type!=32 || ids[ptr].a!=3 || !valid(ids[ptr].b))return false;
    const auto &vec=ids[ids[ptr].b];
    if(vec.type!=23 || vec.b!=4 || !valid(vec.a) || ids[vec.a].type!=22 || ids[vec.a].a!=32)return false;
    std::vector<unsigned> indegree(blocks.size()),masks(blocks.size(),15);
    std::vector<std::vector<size_t>> successors(blocks.size());
    for(size_t i=0;i<blocks.size();++i)for(uint32_t target:blocks[i].next){
        size_t j=0;while(j<blocks.size() && blocks[j].label!=target)++j;
        if(j==blocks.size())return false;
        successors[i].push_back(j);++indegree[j];
    }
    if(indegree[0])return false;
    std::vector<size_t> ready{0};masks[0]=0;size_t visited=0;
    while(!ready.empty()){
        size_t i=ready.back();ready.pop_back();++visited;unsigned out=masks[i]|blocks[i].mask;
        if(blocks[i].ret && out!=15)return false;
        for(size_t j:successors[i]){masks[j]&=out;if(!--indegree[j])ready.push_back(j);}
    }
    return visited==blocks.size();
}
