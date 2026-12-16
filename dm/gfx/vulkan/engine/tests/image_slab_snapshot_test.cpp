#include "../xbg_image_slab_snapshot.h"
#include "../xbg_image_slab_marker.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifdef NDEBUG
#error Tests require assertions
#endif

struct Slab {
    uint32_t mem_type;
    uint64_t size;
    uint32_t live;
    std::vector<std::pair<uint64_t,uint64_t>> free_list;
};
using Slabs=std::vector<std::unique_ptr<Slab>>;
static void push(Slabs &v,uint32_t type,uint64_t size,uint32_t live,
                 std::initializer_list<std::pair<uint64_t,uint64_t>> ranges){
    v.push_back(std::make_unique<Slab>(Slab{type,size,live,ranges}));
}
struct FakeFile {
    using File=int;
    File f=0;std::string text;size_t pos=0,reads=0,closes=0;
    bool opens=true,missing=false,read_error=false,close_error=false;
    File *open(const char *){return opens?&f:nullptr;}
    bool absent(const char *){return missing;}
    int get(File *){++reads;return pos<text.size()?static_cast<unsigned char>(text[pos++]):EOF;}
    bool error(File *){return read_error;}
    int close(File *){++closes;return close_error?EOF:0;}
};

int main(){
    using S=XbgImageSlabSnapshot;
    Slabs empty;
    auto a=S::collect(empty,2);assert(!a.inconsistent && !a.overflow && !a.truncated);
    Slabs slabs;push(slabs,0,100,2,{{0,10},{20,30}});push(slabs,0,100,0,{{0,100}});
    push(slabs,1,80,1,{{30,10}});
    a=S::collect(slabs,2);
    assert(!a.inconsistent && !a.overflow && !a.truncated);
    assert(a.buckets[0].slabs==2 && a.buckets[0].allocated==200 && a.buckets[0].free==140);
    assert(a.buckets[1].slabs==1 && a.buckets[1].allocated==80 && a.buckets[1].free==10);
    a=S::collect(slabs,2,2,4);assert(a.truncated && a.buckets[0].allocated==200 && !a.buckets[1].slabs);
    a=S::collect(slabs,2,3,2);assert(a.truncated && a.buckets[0].allocated==200 && a.buckets[0].free==40);
    a=S::collect(slabs,2,3,4);assert(!a.truncated && !a.inconsistent);

    Slabs bad;push(bad,5,10,1,{{0,2}});bad.push_back(nullptr);
    a=S::collect(bad,2);assert(a.inconsistent && a.buckets[S::Invalid].inconsistent && a.buckets[S::Invalid].slabs==1);
    assert(S::collect(empty,33).inconsistent);
    for(auto ranges: {std::vector<std::pair<uint64_t,uint64_t>>{{4,4},{6,2}},
                      {{9,2}},{{0,0}},{{8,1},{1,1}}}){
        Slabs v;v.push_back(std::make_unique<Slab>(Slab{0,10,1,ranges}));
        assert(S::collect(v,1).inconsistent);
    }
    Slabs wrong_live;push(wrong_live,0,10,0,{{0,5}});
    assert(S::collect(wrong_live,1).inconsistent);
    Slabs occupied;push(occupied,0,10,1,{{0,10}});
    assert(S::collect(occupied,1).inconsistent);
    Slabs zero;push(zero,0,0,0,{});
    assert(S::collect(zero,1).inconsistent);

    const uint64_t max=std::numeric_limits<uint64_t>::max();
    Slabs large;push(large,0,max,1,{{0,max-1}});push(large,0,5,1,{{0,4}});
    a=S::collect(large,1);assert(a.overflow && a.buckets[0].overflow);
    assert(a.buckets[0].allocated==max && a.buckets[0].free==max);
    Slabs overflow_range;push(overflow_range,0,max,1,{{0,max},{0,1}});
    assert(S::collect(overflow_range,1).overflow && S::collect(overflow_range,1).inconsistent);

    using M=XbgImageSlabMarker;
    FakeFile missing;missing.opens=false;missing.missing=true;
    assert(xbg_image_slab_marker(missing,"ignored").status==M::absent && !missing.closes);
    FakeFile denied;denied.opens=false;
    assert(xbg_image_slab_marker(denied,"ignored").status==M::open_error);
    for(const char *text:{"1","1\n","1\r\n","0","0\n","0\r\n"}){
        FakeFile f;f.text=text;
        auto config=xbg_image_slab_marker(f,"ignored");
        assert(config.status==(text[0]=='1'?M::enabled:M::disabled));
        assert(config.present==(text[0]=='1'?600u:0u));
        assert(f.closes==1);
    }
    for(const auto &item:std::vector<std::pair<std::string,uint64_t>>{
            {"1 1",1},{"1 1800\n",1800},{"1 3600\r\n",3600},
            {"1 0000600",600},{"1 1000000",1000000},{"1 "+std::string(29,'0')+"1",1}}){
        FakeFile f;f.text=item.first;auto config=xbg_image_slab_marker(f,"ignored");
        assert(config.status==M::enabled && config.present==item.second && f.closes==1);
    }
    for(const char *text:{"","2","1x","1\r","1\r\nx","1 ","1  1","1\t1",
                          "1 -1","1 +1","1 1 ","1 1\n\n","0 1","1 1x"}){
        FakeFile f;f.text=text;auto config=xbg_image_slab_marker(f,"ignored");
        assert(config.status==M::invalid && config.present==0);
        assert(f.closes==1 && f.reads<=33);
    }
    for(const char *text:{"1 0","1 000","1 1000001","1 18446744073709551615"}){
        FakeFile f;f.text=text;auto config=xbg_image_slab_marker(f,"ignored");
        assert(config.status==M::out_of_range && config.present==0 && f.closes==1);
    }
    for(const char *text:{"1 18446744073709551616","1 999999999999999999999999999999"}){
        FakeFile f;f.text=text;auto config=xbg_image_slab_marker(f,"ignored");
        assert(config.status==M::overflow && config.present==0 && f.closes==1);
    }
    FakeFile too_long;too_long.text="1 "+std::string(40,'9');
    assert(xbg_image_slab_marker(too_long,"ignored").status==M::invalid);
    assert(too_long.reads==33 && too_long.closes==1);
    FakeFile long_newline;long_newline.text="1 "+std::string(29,'0')+"1\n";
    assert(xbg_image_slab_marker(long_newline,"ignored").status==M::invalid && long_newline.reads==33);
    FakeFile binary;binary.text=std::string("1\0",2);
    assert(xbg_image_slab_marker(binary,"ignored").status==M::invalid && binary.closes==1);
    FakeFile read;read.text="1";read.read_error=true;
    assert(xbg_image_slab_marker(read,"ignored").status==M::read_error && read.closes==1);
    FakeFile close;close.text="1";close.close_error=true;
    assert(xbg_image_slab_marker(close,"ignored").status==M::read_error && close.closes==1);
    assert(!xbg_image_slab_marker_message(M::absent) && !xbg_image_slab_marker_message(M::disabled));
    for(auto marker:{M::enabled,M::invalid,M::out_of_range,M::overflow,M::open_error,M::read_error})
        assert(std::string(xbg_image_slab_marker_message(marker)).find("IMAGE_SLAB")!=std::string::npos);
    assert(std::string(xbg_image_slab_marker_message(M::overflow)).find("overflow")!=std::string::npos);
    assert(std::string(xbg_image_slab_marker_message(M::out_of_range)).find("outside")!=std::string::npos);
    assert(!xbg_image_slab_due(true,false,3599,3600));
    assert(xbg_image_slab_due(true,false,3600,3600));
    assert(xbg_image_slab_due(true,false,3650,3600));
    assert(!xbg_image_slab_due(false,false,3600,3600));
    assert(!xbg_image_slab_due(true,true,3600,3600));
    XbgImageSlabMarkerFile real;
    assert(xbg_image_slab_marker(real,"/dev/null").status==M::open_error);
    assert(xbg_image_slab_marker(real,"/dev/null/marker").status==M::open_error);
    assert(xbg_image_slab_marker(real,"/xbg-slab-marker-test-nonexistent-68bf481c").status==M::absent);
    char dir[]="/tmp/xbg-slab-test-XXXXXX";assert(mkdtemp(dir));
    std::string regular=std::string(dir)+"/marker",fifo=std::string(dir)+"/fifo";
    int fd=::open(regular.c_str(),O_CREAT|O_EXCL|O_WRONLY,0600);assert(fd>=0);
    assert(::write(fd,"1 3600\n",7)==7 && ::close(fd)==0);
    auto real_config=xbg_image_slab_marker(real,regular.c_str());
    assert(real_config.status==M::enabled && real_config.present==3600);
    assert(mkfifo(fifo.c_str(),0600)==0);
    assert(xbg_image_slab_marker(real,fifo.c_str()).status==M::open_error);
    assert(::unlink(regular.c_str())==0 && ::unlink(fifo.c_str())==0 && ::rmdir(dir)==0);
    std::puts("PASS image slab snapshot accounting, bounds, overflow, invariants and marker errors");
}
