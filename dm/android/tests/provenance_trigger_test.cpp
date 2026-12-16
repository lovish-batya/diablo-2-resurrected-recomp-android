// CPU/filesystem-only checks; no device or private files.
#include "../provenance_trigger.h"
#include <cassert>
#include <cstdlib>
#include <string>

int main(){
    assert(provenance_private_files("/data/user/0/com.example.debug/files","com.example.debug",10123));
    assert(provenance_private_files("/data/data/com.example.debug/files","com.example.debug",10123));
    assert(provenance_private_files("/data/user/10/com.example.debug/files","com.example.debug",1010123));
    assert(!provenance_private_files("/data/user/0/com.other/files","com.example.debug",10123));
    assert(!provenance_private_files("/storage/emulated/0/Android/data/com.example.debug/files","com.example.debug",10123));
    assert(!provenance_private_files("/data/data/com.example.debug/files/other","com.example.debug",10123));
    assert(!provenance_private_files("/data/data/com.example.debug/files","com.example.debug",1010123));
    assert(!provenance_private_files("/data/data/com.example.debug/files","../com.example.debug",10123));
    assert(!provenance_private_files("/data/data/com.example.debug/files","com.example.debug:other",10123));

    uint64_t first=99;uint32_t count=99;
    auto parse=[&](const char *s){return provenance_request(s,strlen(s),first,count);};
    assert(parse("2300 16\n") && first==2300 && count==16);
    assert(parse("18446744073709551615 1\n") && first==UINT64_MAX && count==1);
    for(const char *s:{"0 1\n","1 0\n","1 65\n","1\n","1 1","1 1x\n",
                       "18446744073709551616 1\n","18446744073709551615 2\n"}){
        first=99;count=99;assert(!parse(s));assert(first==99 && count==99);
    }
    char key[17]="unchanged";
    auto shader=[&](const char *s){return provenance_shader_request(s,strlen(s),key,count);};
    assert(shader("shader 0123456789abcdef 64\n") && !strcmp(key,"0123456789abcdef") && count==64);
    for(const char *s:{"shader 0123456789abcdeF 1\n","shader 0123456789abcdef 0\n",
                       "shader 0123456789abcdef 65\n","shader 0123456789abcdef 1",
                       "shader 0123456789abcdef 1x\n","shader 0123456789abcde 1\n",
                       "shader 0123456789abcdef0 1\n","shader 0123456789abcdef 99999999999999999999\n"}){
        strcpy(key,"unchanged");count=99;assert(!shader(s));assert(!strcmp(key,"unchanged") && count==99);
    }

    char tmp[]="/tmp/dm-prov-XXXXXX";assert(mkdtemp(tmp));
    std::string path=std::string(tmp)+"/request";
    const uint32_t uid=uint32_t(getuid());
    assert(provenance_load_request(path.c_str(),uid,first,count)==0);
    int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0);
    assert(write(fd,"123 2\n",6)==6);assert(!close(fd));
    assert(provenance_load_request(path.c_str(),uid,first,count)==1 && first==123 && count==2);
    assert(provenance_load_request(path.c_str(),uid+1,first,count)==-1);
    assert(!unlink(path.c_str()));
    fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0);
    const char request[]="shader 0123456789abcdef 8\n";
    assert(write(fd,request,sizeof(request)-1)==ssize_t(sizeof(request)-1));assert(!close(fd));
    assert(provenance_load_request(path.c_str(),uid,first,count,key)==1);
    assert(first==0 && count==8 && !strcmp(key,"0123456789abcdef"));
    assert(provenance_load_request(path.c_str(),uid,first,count)==-1);
    assert(!unlink(path.c_str()));
    assert(!symlink("/dev/null",path.c_str()));
    assert(provenance_load_request(path.c_str(),uid,first,count)==-1);
    assert(!unlink(path.c_str()));
    assert(!mkfifo(path.c_str(),0600));
    assert(provenance_load_request(path.c_str(),uid,first,count)==-1);
    assert(!unlink(path.c_str()));
    assert(!rmdir(tmp));
}
