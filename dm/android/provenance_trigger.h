#pragma once
// Pure validation helpers for the debug-only Android provenance request.
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static bool provenance_private_files(const char *cwd,const char *process,uint32_t uid){
    if(!cwd || !process || !*process)return false;
    for(const char *p=process;*p;++p)
        if(!((*p>='a' && *p<='z') || (*p>='A' && *p<='Z') ||
             (*p>='0' && *p<='9') || *p=='.' || *p=='_'))return false;
    char expected[1024];
    int n=snprintf(expected,sizeof(expected),"/data/user/%u/%s/files",uid/100000u,process);
    if(n>0 && size_t(n)<sizeof(expected) && !strcmp(cwd,expected))return true;
    if(uid/100000u)return false;
    n=snprintf(expected,sizeof(expected),"/data/data/%s/files",process);
    return n>0 && size_t(n)<sizeof(expected) && !strcmp(cwd,expected);
}

// Complete decimal "first count\n" request. Both numbers are mandatory.
static bool provenance_request(const char *s,size_t n,uint64_t &first,uint32_t &count){
    if(!s || !n || s[n-1]!='\n')return false;
    size_t i=0;
    auto space=[](char c){return c==' ' || c=='\t' || c=='\r' || c=='\n';};
    auto number=[&](uint64_t &v){
        if(i==n || s[i]<'0' || s[i]>'9')return false;
        v=0;
        do {
            unsigned d=unsigned(s[i]-'0');
            if(v>(UINT64_MAX-d)/10)return false;
            v=v*10+d;++i;
        }while(i<n && s[i]>='0' && s[i]<='9');
        return true;
    };
    uint64_t f=0,c=0;
    if(!number(f) || !f || i==n || !space(s[i]))return false;
    while(i<n && space(s[i]))++i;
    if(!number(c) || !c || c>64)return false;
    while(i<n && space(s[i]))++i;
    if(i!=n || f>UINT64_MAX-(c-1))return false;
    first=f;count=uint32_t(c);return true;
}

// Complete "shader <16 lowercase hex> <count>\n" request.
static bool provenance_shader_request(const char *s,size_t n,char key[17],uint32_t &count){
    if(!s || !key || n<26 || s[n-1]!='\n' || memcmp(s,"shader ",7))return false;
    char parsed[17];
    for(size_t j=0;j<16;++j){
        char c=s[7+j];
        if(!((c>='0' && c<='9') || (c>='a' && c<='f')))return false;
        parsed[j]=c;
    }
    parsed[16]=0;
    size_t i=23;
    auto space=[](char c){return c==' ' || c=='\t' || c=='\r' || c=='\n';};
    if(i==n || !space(s[i]))return false;
    while(i<n && space(s[i]))++i;
    if(i==n || s[i]<'0' || s[i]>'9')return false;
    uint32_t c=0;
    do{
        unsigned digit=unsigned(s[i]-'0');
        if(c>6 || (c==6 && digit>4))return false;
        c=c*10+digit;++i;
    }while(i<n && s[i]>='0' && s[i]<='9');
    while(i<n && space(s[i]))++i;
    if(!c || i!=n)return false;
    memcpy(key,parsed,sizeof(parsed));count=c;return true;
}

// 0 absent, -1 rejected/IO error, 1 valid. Never follow symlinks or block on a FIFO.
static int provenance_load_request(const char *path,uint32_t uid,uint64_t &first,uint32_t &count,char *shader=nullptr){
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return errno==ENOENT?0:-1;
    struct stat st{},after{};char text[81];size_t n=0;bool valid=false;
    if(!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==uid && st.st_size>0 && st.st_size<ssize_t(sizeof(text))){
        while(n<size_t(st.st_size)){
            ssize_t r=read(fd,text+n,size_t(st.st_size)-n);
            if(r<=0)break;
            n+=size_t(r);
        }
#ifdef __APPLE__
        valid=n==size_t(st.st_size) && !fstat(fd,&after) && after.st_size==st.st_size &&
              after.st_mtimespec.tv_sec==st.st_mtimespec.tv_sec && after.st_mtimespec.tv_nsec==st.st_mtimespec.tv_nsec &&
              after.st_ctimespec.tv_sec==st.st_ctimespec.tv_sec && after.st_ctimespec.tv_nsec==st.st_ctimespec.tv_nsec;
#else
        valid=n==size_t(st.st_size) && !fstat(fd,&after) && after.st_size==st.st_size &&
              after.st_mtim.tv_sec==st.st_mtim.tv_sec && after.st_mtim.tv_nsec==st.st_mtim.tv_nsec &&
              after.st_ctim.tv_sec==st.st_ctim.tv_sec && after.st_ctim.tv_nsec==st.st_ctim.tv_nsec;
#endif
    }
    if(close(fd))valid=false;
    if(!valid)return -1;
    if(provenance_request(text,n,first,count)){if(shader)shader[0]=0;return 1;}
    if(shader && provenance_shader_request(text,n,shader,count)){first=0;return 1;}
    return -1;
}
