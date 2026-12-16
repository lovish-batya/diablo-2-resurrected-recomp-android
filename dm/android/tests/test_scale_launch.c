#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../scale_launch.h"

struct values { const char *scale, *dyn, *gpu; int count, fail, tamper; };
static int put(const char *k, const char *v, int replace, void *ctx) {
    struct values *e = ctx;
    assert(replace == 1);
    if (++e->count == e->fail) return -1;
    if (!strcmp(k,"DM_3D_SCALE")) e->scale = v;
    else if (!strcmp(k,"DM_3D_SCALE_DYN")) e->dyn = v;
    else if (!strcmp(k,"DM_3D_SCALE_GPU")) e->gpu = v;
    else return -1;
    return 0;
}
static const char *get(const char *k, void *ctx) {
    struct values *e = ctx;
    if (e->tamper && !strcmp(k,"DM_3D_SCALE_DYN")) return "1";
    return !strcmp(k,"DM_3D_SCALE") ? e->scale :
           !strcmp(k,"DM_3D_SCALE_DYN") ? e->dyn :
           !strcmp(k,"DM_3D_SCALE_GPU") ? e->gpu : NULL;
}
static int real_put(const char *k, const char *v, int replace, void *ctx) {
    (void)ctx; return setenv(k,v,replace);
}
static const char *real_get(const char *k, void *ctx) { (void)ctx; return getenv(k); }
int main(void) {
    const char *ok = "com.lovish.d2rmobile.testprobe";
    char dir[] = "/tmp/dm-scale-launch-XXXXXX", path[256];
    assert(mkdtemp(dir));
    assert(snprintf(path,sizeof path,"%s/debug.env",dir)>0);
    assert(probe_debug_file_absent(path));
    FILE *f=fopen(path,"wb"); assert(f && !fclose(f));
    assert(!probe_debug_file_absent(path));
    assert(!unlink(path) && !symlink("missing",path));
    assert(!probe_debug_file_absent(path));
    assert(!unlink(path) && !mkdir(path,0700));
    assert(!probe_debug_file_absent(path));
    assert(!rmdir(path));
    f=fopen(path,"wb"); assert(f && !fclose(f));
    char child[280]; assert(snprintf(child,sizeof child,"%s/child",path)>0);
    assert(!probe_debug_file_absent(child)); /* ENOTDIR is not absence */
    assert(!unlink(path) && !rmdir(dir));
    assert(!probe_debug_file_absent(NULL));
    // Both inherited/general-env dynamic controllers and scale are overwritten.
    for (int n=60;n<=75;n+=15) {
        struct probe_state s={0};
        struct values e={"1.00","1","1",0,0,0};
        assert(!probe_arm(&s,ok,n,1,0) && !probe_apply(&s,put,get,&e));
        assert(!probe_verify(&s,get,&e));
        assert(!strcmp(e.scale,n==60?"0.60":"0.75"));
        assert(!strcmp(e.dyn,"0") && !strcmp(e.gpu,"0"));
        e.scale="0.85";
        assert(probe_verify(&s,get,&e)==-1 && s.phase==PROBE_FAILED);
        assert(probe_apply(&s,put,get,&e)==-1);
    }
    for (int fail=1;fail<=3;fail++) {
        struct probe_state s={0}; struct values e={0}; e.fail=fail;
        assert(!probe_arm(&s,ok,60,1,0));
        assert(probe_apply(&s,put,get,&e)==-1 && s.phase==PROBE_FAILED);
    }
    struct probe_state s={0}; struct values e={0}; e.tamper=1;
    assert(!probe_arm(&s,ok,60,1,0) && probe_apply(&s,put,get,&e)==-1);
    s=(struct probe_state){0}; assert(probe_arm(&s,"com.lovish.d2rmobile",60,1,0)==-1);
    s=(struct probe_state){0}; assert(probe_arm(&s,ok,61,1,0)==-1);
    s=(struct probe_state){0}; assert(probe_arm(&s,ok,60,0,0)==-1);
    s=(struct probe_state){0}; assert(probe_arm(&s,ok,60,1,1)==-1);
    s=(struct probe_state){0}; assert(!probe_arm(&s,ok,60,1,0) && probe_arm(&s,ok,75,1,0)==-1);
    s=(struct probe_state){0};
    assert(!setenv("DM_3D_SCALE","1.00",1) && !setenv("DM_3D_SCALE_DYN","1",1));
    assert(!setenv("DM_3D_SCALE_GPU","1",1));
    assert(!probe_arm(&s,ok,75,1,0) && !probe_apply(&s,real_put,real_get,NULL));
    assert(!strcmp(getenv("DM_3D_SCALE"),"0.75"));
    assert(!strcmp(getenv("DM_3D_SCALE_DYN"),"0") && !strcmp(getenv("DM_3D_SCALE_GPU"),"0"));
    puts("PASS native scale, precedence, failure, conflict and one-shot tests");
}
