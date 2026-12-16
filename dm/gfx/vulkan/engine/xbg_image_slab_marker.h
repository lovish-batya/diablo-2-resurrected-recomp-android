#pragma once
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <fcntl.h>
#include <limits>
#include <sys/stat.h>
#include <unistd.h>

enum class XbgImageSlabMarker { absent, disabled, enabled, invalid, out_of_range, overflow, open_error, read_error };
constexpr uint64_t XBG_IMAGE_SLAB_DEFAULT_PRESENT=600;
constexpr uint64_t XBG_IMAGE_SLAB_MAX_PRESENT=1000000;
struct XbgImageSlabConfig {
    XbgImageSlabMarker status;
    uint64_t present=0;
};

inline bool xbg_image_slab_due(bool enabled,bool done,uint64_t present,uint64_t requested){
    return enabled && !done && present>=requested;
}

struct XbgImageSlabMarkerFile {
    using File=FILE;
    int open_errno=0;
    File *open(const char *path){
        int fd=::open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
        if(fd<0){open_errno=errno;return nullptr;}
        struct stat st{};
        if(fstat(fd,&st)!=0){open_errno=errno;::close(fd);return nullptr;}
        if(!S_ISREG(st.st_mode)){open_errno=EINVAL;::close(fd);return nullptr;}
        File *f=fdopen(fd,"rb");
        if(!f){open_errno=errno;::close(fd);}
        return f;
    }
    bool absent(const char *path){
        if(open_errno!=ENOENT)return false;
        struct stat st{};
        return lstat(path,&st)!=0 && errno==ENOENT;
    }
    int get(File *f){return std::fgetc(f);}
    bool error(File *f){return std::ferror(f)!=0;}
    int close(File *f){return std::fclose(f);}
};

// Read at most 33 bytes; byte 33 proves the 32-byte marker limit was exceeded.
template<class IO>
XbgImageSlabConfig xbg_image_slab_marker(IO &io,const char *path){
    auto *f=io.open(path);
    if(!f)return {io.absent(path)?XbgImageSlabMarker::absent:XbgImageSlabMarker::open_error};
    char text[33];unsigned n=0;
    while(n<sizeof text){int c=io.get(f);if(c==EOF)break;text[n++]=char(c);}
    bool bad=io.error(f);
    if(io.close(f)!=0)bad=true;
    if(bad)return {XbgImageSlabMarker::read_error};
    if(n>32)return {XbgImageSlabMarker::invalid};
    if(n && text[n-1]=='\n'){--n;if(n && text[n-1]=='\r')--n;}
    if(n==1 && text[0]=='0')return {XbgImageSlabMarker::disabled};
    if(n==1 && text[0]=='1')return {XbgImageSlabMarker::enabled,XBG_IMAGE_SLAB_DEFAULT_PRESENT};
    if(n<3 || text[0]!='1' || text[1]!=' ')return {XbgImageSlabMarker::invalid};
    uint64_t present=0;bool overflow=false;
    for(unsigned i=2;i<n;++i){
        if(text[i]<'0' || text[i]>'9')return {XbgImageSlabMarker::invalid};
        const unsigned digit=unsigned(text[i]-'0');
        if(present>(std::numeric_limits<uint64_t>::max()-digit)/10)overflow=true;
        else if(!overflow)present=present*10+digit;
    }
    if(overflow)return {XbgImageSlabMarker::overflow};
    if(!present || present>XBG_IMAGE_SLAB_MAX_PRESENT)return {XbgImageSlabMarker::out_of_range};
    return {XbgImageSlabMarker::enabled,present};
}

inline const char *xbg_image_slab_marker_message(XbgImageSlabMarker marker){
    switch(marker){
    case XbgImageSlabMarker::enabled:return "NVN IMAGE_SLAB diagnostic enabled (gfx-image-slab-snapshot)";
    case XbgImageSlabMarker::invalid:return "NVN IMAGE_SLAB marker rejected: invalid content (diagnostic disabled)";
    case XbgImageSlabMarker::out_of_range:return "NVN IMAGE_SLAB marker rejected: present threshold outside 1..1000000 (diagnostic disabled)";
    case XbgImageSlabMarker::overflow:return "NVN IMAGE_SLAB marker rejected: present threshold overflow (diagnostic disabled)";
    case XbgImageSlabMarker::open_error:return "NVN IMAGE_SLAB marker open failed (diagnostic disabled)";
    case XbgImageSlabMarker::read_error:return "NVN IMAGE_SLAB marker read or close failed (diagnostic disabled)";
    case XbgImageSlabMarker::absent:case XbgImageSlabMarker::disabled:return nullptr;
    }
    return nullptr;
}
