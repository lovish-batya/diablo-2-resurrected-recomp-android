#include <assert.h>
#include <stddef.h>
#include "../dm_prof.h"

int thread_selfcounts(int type, void *buf, size_t nbytes) {
    (void)type; (void)buf; (void)nbytes;
    assert(!"instruction counter must not be used by time mode");
    return -1;
}

int main(void) {
    volatile unsigned work = 0;
    for (int read = 0; read < 600; read++) {
        DM_PROF(0, "work", for (int i = 0; i < 1000; i++) work += (unsigned)i);
        dm_ipf_frame(0);
    }
    return work == 0;
}
