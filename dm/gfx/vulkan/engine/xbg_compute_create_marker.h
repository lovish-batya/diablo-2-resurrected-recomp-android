#pragma once
#include <cerrno>
#include <cstdio>
#include <sys/stat.h>

enum class XbgComputeMarker { absent, disabled, enabled, invalid, open_error, read_error };

inline const char *xbg_compute_marker_message(XbgComputeMarker marker){
    switch(marker){
    case XbgComputeMarker::enabled:return "NVN COMPUTE_CREATE diagnostic enabled (gfx-compute-create-timing)";
    case XbgComputeMarker::invalid:return "NVN COMPUTE_CREATE marker rejected: invalid content (diagnostic disabled)";
    case XbgComputeMarker::open_error:return "NVN COMPUTE_CREATE marker open failed (diagnostic disabled)";
    case XbgComputeMarker::read_error:return "NVN COMPUTE_CREATE marker read or close failed (diagnostic disabled)";
    case XbgComputeMarker::absent:case XbgComputeMarker::disabled:return nullptr;
    }
    return nullptr;
}

struct XbgComputeMarkerFile {
    using File=FILE;
    int open_errno=0;
    File *open(const char *path){File *f=std::fopen(path,"rb");if(!f)open_errno=errno;return f;}
    bool absent(const char *path){
        if(open_errno!=ENOENT)return false;
        struct stat st{};
        return lstat(path,&st)!=0 && errno==ENOENT;
    }
    int get(File *f){return std::fgetc(f);}
    bool error(File *f){return std::ferror(f)!=0;}
    int close(File *f){return std::fclose(f);}
};

// At most four bytes are read: the fourth proves the marker is too long.
// The injected operations allow deterministic tests of read and close errors.
template<class IO>
XbgComputeMarker xbg_compute_create_marker(IO &io,const char *path){
    auto *f=io.open(path);
    if(!f)return io.absent(path)?XbgComputeMarker::absent:XbgComputeMarker::open_error;
    char text[4];unsigned n=0;
    while(n<sizeof text){int c=io.get(f);if(c==EOF)break;text[n++]=char(c);}
    bool bad=io.error(f);
    if(io.close(f)!=0)bad=true;
    if(bad)return XbgComputeMarker::read_error;
    if(!(n==1 || (n==2 && text[1]=='\n') || (n==3 && text[1]=='\r' && text[2]=='\n')))
        return XbgComputeMarker::invalid;
    if(text[0]=='1')return XbgComputeMarker::enabled;
    if(text[0]=='0')return XbgComputeMarker::disabled;
    return XbgComputeMarker::invalid;
}
