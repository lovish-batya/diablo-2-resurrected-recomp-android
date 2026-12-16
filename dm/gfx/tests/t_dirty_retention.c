// Synthetic allocation-path test: no guest assets, fault-handler invocation, or GPU.
#include "../nvn/nvn_dirty.c"

void dm_fault_hook_register(int (*fn)(void *, int, void *)) { (void)fn; }
void dm_guest_write_prep_register(void (*fn)(void *, size_t)) { (void)fn; }

static void check(int condition, const char *what) {
    if (!condition) { fprintf(stdout, "FAIL: %s\n", what); exit(1); }
}

static void *grow_thread(void *arg) {
    size_t pages = (size_t)(uintptr_t)arg;
    size_t pg = (size_t)getpagesize(), len = pages * pg;
    void *p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    check(p != MAP_FAILED, "stress mmap");
    for (int i = 0; i < 50; i++) {
        nvn_dirty_add_range(p, len);
        nvn_dirty_remove_range(p);
    }
    check(munmap(p, len) == 0, "stress munmap");
    return NULL;
}

int main(int argc, char **argv) {
    check(argc == 2, "mode argument");
    int enabled = strcmp(argv[1], "on") == 0;
    int stress = strcmp(argv[1], "stress") == 0;
    int invalid = strcmp(argv[1], "invalid") == 0 || strcmp(argv[1], "whitespace") == 0 || strcmp(argv[1], "one-extra") == 0;
    if (enabled || stress) setenv("DM_NVN_DIRTY_RETENTION", "1", 1);
    else if (strcmp(argv[1], "zero") == 0) setenv("DM_NVN_DIRTY_RETENTION", "0", 1);
    else if (strcmp(argv[1], "empty") == 0) setenv("DM_NVN_DIRTY_RETENTION", "", 1);
    else if (strcmp(argv[1], "invalid") == 0) setenv("DM_NVN_DIRTY_RETENTION", "yes", 1);
    else if (strcmp(argv[1], "whitespace") == 0) setenv("DM_NVN_DIRTY_RETENTION", " ", 1);
    else if (strcmp(argv[1], "one-extra") == 0) setenv("DM_NVN_DIRTY_RETENTION", "01", 1);
    else { check(strcmp(argv[1], "unset") == 0, "unknown mode"); unsetenv("DM_NVN_DIRTY_RETENTION"); }

    int fds[2]; check(pipe(fds) == 0, "pipe");
    int saved = dup(STDERR_FILENO); check(saved >= 0, "dup stderr");
    check(dup2(fds[1], STDERR_FILENO) >= 0, "capture stderr"); close(fds[1]);
    size_t pg = (size_t)getpagesize();
    void *mem = mmap(NULL, 16 * pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    check(mem != MAP_FAILED, "mmap");
    char *a = mem, *b = a + 8 * pg;
    nvn_dirty_add_range(a, pg);             // first allocation: zero superseded
    if (stress) {
        pthread_t threads[4];
        for (uintptr_t i = 0; i < 4; i++) check(pthread_create(&threads[i], NULL, grow_thread, (void *)((i + 1) * 8)) == 0, "create thread");
        for (int i = 0; i < 4; i++) check(pthread_join(threads[i], NULL) == 0, "join thread");
    } else {
        nvn_dirty_add_range(b, 2 * pg);     // another slot: still zero
        nvn_dirty_remove_range(a);
        nvn_dirty_add_range(a + 1, 3 * pg); // rounds to 4 pages; supersedes 1
        check(g_r[0].cap == 4, "unaligned range rounds to page boundaries");
        nvn_dirty_remove_range(b);
        nvn_dirty_add_range(b, 4 * pg);     // supersedes 2 pages
        nvn_dirty_remove_range(a);
        nvn_dirty_add_range(a, 4 * pg);     // same size, no replacement
        nvn_dirty_remove_range(a);
        nvn_dirty_add_range(a, pg);         // smaller size, no replacement
        nvn_dirty_remove_range(b);
        nvn_dirty_add_range(b, 6 * pg);     // supersedes 4 pages
        check(nvn_dirty_tracked(a, pg) && nvn_dirty_tracked(b, 6 * pg), "ranges remain tracked");
        check(!nvn_dirty_since(a, pg, nvn_dirty_now()), "reused range remains clean");
        nvn_dirty_remove_range(b);
    }
    nvn_dirty_remove_range(a);
    check(munmap(mem, 16 * pg) == 0, "munmap");
    fflush(stderr); check(dup2(saved, STDERR_FILENO) >= 0, "restore stderr"); close(saved);

    char log[8192]; size_t used = 0; ssize_t n;
    while ((n = read(fds[0], log + used, sizeof log - 1 - used)) > 0) used += (size_t)n;
    check(n == 0 && used < sizeof log - 1, "read complete log"); close(fds[0]); log[used] = 0;
    check(g_retention_diag == !!(enabled || stress), "opt-in mode");
    if (!enabled && !stress) {
        const char *expected = invalid ? "[dm] dirty-retention: invalid DM_NVN_DIRTY_RETENTION; expected 0 or 1, diagnostic disabled\n" : "";
        check(strcmp(log, expected) == 0, "disabled: expected warning only");
        check(!g_retention_bytes && !g_retention_replacements, "disabled: no accounting");
    } else {
        uint64_t values[256] = {0}; unsigned char seen[256] = {0};
        unsigned lines = 0;
        char *save = NULL;
        for (char *line = strtok_r(log, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
            unsigned long long bytes, count; int saturated, consumed = 0;
            int matched = sscanf(line, "[dm] dirty-retention superseded_requested_bytes=%llu replacements=%llu saturated=%d (not RSS/PSS; excludes current arrays)%n",
                                 &bytes, &count, &saturated, &consumed);
            check(matched == 3 && consumed && !line[consumed] && !saturated && count < 256, "aggregate-only report format");
            check(!seen[count], "unique replacement snapshot");
            seen[count] = 1; values[count] = bytes; lines++;
        }
        check(lines == g_retention_replacements + 1 && seen[0] && values[0] == 0, "initial and replacement reports");
        for (uint64_t i = 1; i <= g_retention_replacements; i++)
            check(seen[i] && values[i] > values[i - 1], "ordered snapshots have increasing bytes");
        check(values[g_retention_replacements] == g_retention_bytes, "final aggregate");
        if (!stress) {
            check(g_retention_replacements == 3, "only growth replaces arrays");
            check(g_retention_bytes == 7 * (1 + sizeof(_Atomic uint64_t)), "sum of old requested sizes");
        }
        // Verify overflow is explicit rather than wrapping. This is diagnostic state only.
        g_retention_bytes = UINT64_MAX - 1; g_retention_replacements = UINT64_MAX;
        retention_note(1);
        check(g_retention_saturated && g_retention_bytes == UINT64_MAX &&
              g_retention_replacements == UINT64_MAX, "saturated counters");
        if (SIZE_MAX > UINT64_MAX / (1 + sizeof(_Atomic uint64_t))) {
            g_retention_bytes = 0; g_retention_replacements = 0; g_retention_saturated = 0;
            retention_note(SIZE_MAX);
            check(g_retention_saturated && g_retention_bytes == UINT64_MAX &&
                  g_retention_replacements == 1, "saturated multiplication");
        }
    }
    printf("t_dirty_retention %s: PASS\n", argv[1]);
    return 0;
}
