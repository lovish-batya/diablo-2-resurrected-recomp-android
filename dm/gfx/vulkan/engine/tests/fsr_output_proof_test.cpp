#include "../xbg_fsr_output_proof.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <vector>

using Words=std::vector<uint32_t>;
static void op(Words &w,uint32_t code,std::initializer_list<uint32_t> v){
    w.push_back((uint32_t(v.size()+1)<<16)|code);w.insert(w.end(),v);
}
static Words module(){
    Words w{0x07230203,0x00010300,0,128,0};
    op(w,17,{1});op(w,14,{0,1});op(w,15,{4,30,0x6e69616d,0,20});
    op(w,16,{30,7});op(w,71,{20,30,0});
    op(w,19,{1});op(w,20,{2});op(w,22,{3,32});op(w,23,{4,3,4});
    op(w,21,{5,32,0});op(w,32,{6,3,4});op(w,32,{7,3,3});op(w,33,{8,1});
    op(w,43,{3,10,0x3f800000});op(w,43,{5,11,0});op(w,43,{5,12,1});
    op(w,43,{5,13,2});op(w,43,{5,14,3});op(w,44,{4,15,10,10,10,10});
    op(w,41,{2,16});op(w,59,{6,20,3});op(w,54,{1,30,0,8});op(w,248,{40});
    return w;
}
static bool finish(Words w){op(w,56,{});return xbg_fsr_definite_output(w.data(),w.size());}
int main(int argc,char **argv){
    if(argc==2){
        std::ifstream input(argv[1],std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(input)),{});
        if(!input.is_open() || input.bad() || bytes.size()%4)return 2;
        Words words(bytes.size()/4);std::memcpy(words.data(),bytes.data(),bytes.size());
        return xbg_fsr_definite_output(words.data(),words.size())?0:1;
    }
    if(argc!=1)return 2;
    {auto w=module();op(w,62,{20,15});op(w,253,{});assert(finish(w));}
    {auto w=module();op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,250,{16,41,42});op(w,248,{41});op(w,62,{20,15});op(w,249,{43});
     op(w,248,{42});op(w,62,{20,15});op(w,249,{43});op(w,248,{43});op(w,253,{});assert(finish(w));}
    {auto w=module();op(w,250,{16,41,42});op(w,248,{41});op(w,62,{20,15});op(w,253,{});
     op(w,248,{42});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,250,{16,41,42});op(w,248,{41});op(w,62,{20,15});op(w,249,{43});
     op(w,248,{42});op(w,249,{43});op(w,248,{43});op(w,253,{});assert(!finish(w));}
    {auto w=module();for(uint32_t c=0;c<4;c++){op(w,65,{7,50+c,20,11+c});op(w,62,{50+c,10});}
     op(w,253,{});assert(finish(w));}
    {auto w=module();for(uint32_t c=0;c<3;c++){op(w,65,{7,50+c,20,11+c});op(w,62,{50+c,10});}
     op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,83,{6,50,20});op(w,62,{50,15});op(w,253,{});assert(finish(w));}
    {auto w=module();op(w,83,{6,50,20});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,65,{7,50,20,11});op(w,83,{7,51,50});op(w,62,{51,10});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,65,{7,50,20,16});op(w,62,{50,10});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,245,{6,50,20,40});op(w,62,{50,15});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,62,{20,15});op(w,999,{});op(w,253,{});assert(!finish(w));}
    for(uint32_t code:{252u,4416u,5380u}){auto w=module();op(w,62,{20,15});op(w,code,{});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,62,{20,15});op(w,63,{20,20});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,62,{20,15});op(w,57,{1,50,30});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,62,{20,15});op(w,246,{41,42,0});op(w,249,{41});op(w,248,{41});op(w,253,{});assert(!finish(w));}
    {auto w=module();op(w,249,{41});op(w,248,{41});op(w,249,{40});assert(!finish(w));}
    {auto w=module();op(w,62,{20,15});op(w,253,{});w.pop_back();assert(!finish(w));}
}
