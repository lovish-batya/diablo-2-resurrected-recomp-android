#include "../xbg_compute_create_marker.h"
#include <cassert>
#include <cstdio>
#include <string>

#ifdef NDEBUG
#error Tests require assertions
#endif

struct FakeFile {
    using File=int;
    File file=0;
    std::string contents;
    size_t index=0, reads=0, closes=0;
    bool opens=true, missing=false, read_fails=false, close_fails=false;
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

int main(){
    using M=XbgComputeMarker;
    FakeFile missing;missing.opens=false;missing.missing=true;
    assert(xbg_compute_create_marker(missing,"ignored")==M::absent && !missing.closes);
    FakeFile denied;denied.opens=false;
    assert(xbg_compute_create_marker(denied,"ignored")==M::open_error && !denied.closes);
    for(const char *s:{"1","1\n","1\r\n","0","0\n","0\r\n"}){
        FakeFile f;f.contents=s;
        assert(xbg_compute_create_marker(f,"ignored")==(s[0]=='1'?M::enabled:M::disabled));
        assert(f.closes==1);
    }
    for(const char *s:{"","2","\n","1\r","1x","1\nx","1\r\nx"," 1","1\n\n"}){
        FakeFile f;f.contents=s;
        assert(xbg_compute_create_marker(f,"ignored")==M::invalid && f.closes==1);
        assert(f.reads<=4);
    }
    FakeFile binary;binary.contents=std::string("1\0",2);
    assert(xbg_compute_create_marker(binary,"ignored")==M::invalid && binary.closes==1);
    FakeFile read_error;read_error.contents="1";read_error.read_fails=true;
    assert(xbg_compute_create_marker(read_error,"ignored")==M::read_error && read_error.closes==1);
    FakeFile close_error;close_error.contents="1";close_error.close_fails=true;
    assert(xbg_compute_create_marker(close_error,"ignored")==M::read_error && close_error.closes==1);
    assert(!xbg_compute_marker_message(M::absent) && !xbg_compute_marker_message(M::disabled));
    assert(std::string(xbg_compute_marker_message(M::enabled)).find("enabled")!=std::string::npos);
    assert(std::string(xbg_compute_marker_message(M::invalid)).find("rejected")!=std::string::npos);
    assert(std::string(xbg_compute_marker_message(M::open_error)).find("open failed")!=std::string::npos);
    assert(std::string(xbg_compute_marker_message(M::read_error)).find("read or close failed")!=std::string::npos);

    // Exercise the real stdio adapter as well as deterministic injected errors.
    XbgComputeMarkerFile real;
    assert(xbg_compute_create_marker(real,"/dev/null")==M::invalid);
    assert(xbg_compute_create_marker(real,"/dev/null/marker")==M::open_error);
    assert(xbg_compute_create_marker(real,"/xbg-marker-test-nonexistent-68bf481c")==M::absent);
    std::puts("PASS compute marker: absent, enabled, disabled, malformed, open/read/close errors");
}
