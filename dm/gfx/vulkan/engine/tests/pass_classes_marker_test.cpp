#include "../xbg_pass_classes_marker.h"
#include <cassert>
#include <cstdio>
#include <string>
#include <unistd.h>

#ifdef NDEBUG
#error Tests require assertions
#endif

struct FakeFile {
    using File=int;
    File file=0;
    std::string contents;
    size_t index=0,reads=0,closes=0;
    bool opens=true,missing=false,read_fails=false,close_fails=false;
    File *open(const char *){return opens?&file:nullptr;}
    bool absent(const char *){return missing;}
    int get(File *){
        ++reads;
        if(index==contents.size())return EOF;
        return static_cast<unsigned char>(contents[index++]);
    }
    bool error(File *){return read_fails;}
    int close(File *){++closes;return close_fails?EOF:0;}
};

int main(int argc,char **argv){
    assert(argc==2);
    using M=XbgPassClassesMarker;
    FakeFile absent;absent.opens=false;absent.missing=true;
    assert(xbg_pass_classes_marker(absent,"unused")==M::absent && !absent.closes);
    FakeFile denied;denied.opens=false;
    assert(xbg_pass_classes_marker(denied,"unused")==M::open_error && !denied.closes);
    for(const char *text:{"1","1\n","1\r\n","0","0\n","0\r\n"}){
        FakeFile f;f.contents=text;
        assert(xbg_pass_classes_marker(f,"unused")==(text[0]=='1'?M::enabled:M::disabled));
        assert(f.closes==1);
    }
    for(const char *text:{"","2","\n","1\r","1x","1\nx","1\r\nx"," 1","1\n\n"}){
        FakeFile f;f.contents=text;
        assert(xbg_pass_classes_marker(f,"unused")==M::invalid && f.closes==1 && f.reads<=4);
    }
    FakeFile binary;binary.contents=std::string("1\0",2);
    assert(xbg_pass_classes_marker(binary,"unused")==M::invalid);
    FakeFile read;read.contents="1";read.read_fails=true;
    assert(xbg_pass_classes_marker(read,"unused")==M::read_error && read.closes==1);
    FakeFile close;close.contents="1";close.close_fails=true;
    assert(xbg_pass_classes_marker(close,"unused")==M::close_error && close.closes==1);
    FakeFile both;both.read_fails=true;both.close_fails=true;
    assert(xbg_pass_classes_marker(both,"unused")==M::read_close_error && both.closes==1);
    assert(std::string(xbg_pass_classes_marker_status(M::absent))=="absent");
    assert(std::string(xbg_pass_classes_marker_status(M::invalid))=="invalid_content");
    assert(std::string(xbg_pass_classes_marker_status(M::open_error))=="open_error");
    assert(std::string(xbg_pass_classes_marker_status(M::read_error))=="read_error");
    assert(std::string(xbg_pass_classes_marker_status(M::close_error))=="close_error");
    assert(std::string(xbg_pass_classes_marker_status(M::read_close_error))=="read_and_close_error");

    // Test the production stdio adapter against only temporary local files.
    std::string path=std::string(argv[1])+"/marker";
    XbgComputeMarkerFile real;
    assert(xbg_pass_classes_marker(real,path.c_str())==M::absent);
    FILE *f=std::fopen(path.c_str(),"wb");assert(f);
    assert(std::fputs("1\n",f)>=0 && std::fclose(f)==0);
    assert(xbg_pass_classes_marker(real,path.c_str())==M::enabled);
    assert(xbg_pass_classes_marker(real,(path+"/child").c_str())==M::open_error);
    std::string link=std::string(argv[1])+"/dangling";
    assert(symlink("nonexistent",link.c_str())==0);
    assert(xbg_pass_classes_marker(real,link.c_str())==M::open_error);
    std::puts("PASS GPASS marker: absent, valid, malformed, open/read/close errors");
}
