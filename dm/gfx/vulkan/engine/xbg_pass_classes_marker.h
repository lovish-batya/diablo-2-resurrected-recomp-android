#pragma once
#include "xbg_compute_create_marker.h" // Existing stdio adapter and absent-path check.

enum class XbgPassClassesMarker {
    absent, disabled, enabled, invalid, open_error, read_error, close_error, read_close_error
};

inline const char *xbg_pass_classes_marker_status(XbgPassClassesMarker marker){
    switch(marker){
    case XbgPassClassesMarker::absent:return "absent";
    case XbgPassClassesMarker::disabled:return "disabled";
    case XbgPassClassesMarker::enabled:return "enabled";
    case XbgPassClassesMarker::invalid:return "invalid_content";
    case XbgPassClassesMarker::open_error:return "open_error";
    case XbgPassClassesMarker::read_error:return "read_error";
    case XbgPassClassesMarker::close_error:return "close_error";
    case XbgPassClassesMarker::read_close_error:return "read_and_close_error";
    }
    return "unknown";
}

// Limit reads to four bytes; a fourth byte makes even "1\r\n" invalid.
// Always close a successfully opened file, including on read errors.
template<class IO>
XbgPassClassesMarker xbg_pass_classes_marker(IO &io,const char *path){
    auto *f=io.open(path);
    if(!f)return io.absent(path)?XbgPassClassesMarker::absent:XbgPassClassesMarker::open_error;
    char text[4];unsigned n=0;
    while(n<sizeof text){int c=io.get(f);if(c==EOF)break;text[n++]=char(c);}
    bool read_error=io.error(f),close_error=io.close(f)!=0;
    if(read_error && close_error)return XbgPassClassesMarker::read_close_error;
    if(read_error)return XbgPassClassesMarker::read_error;
    if(close_error)return XbgPassClassesMarker::close_error;
    if(!(n==1 || (n==2 && text[1]=='\n') || (n==3 && text[1]=='\r' && text[2]=='\n')))
        return XbgPassClassesMarker::invalid;
    if(text[0]=='1')return XbgPassClassesMarker::enabled;
    if(text[0]=='0')return XbgPassClassesMarker::disabled;
    return XbgPassClassesMarker::invalid;
}
