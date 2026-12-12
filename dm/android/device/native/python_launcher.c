/* Minimal python launcher so the project's existing scripts can run unchanged as subprocesses on Android.
 * Module search paths come from DM_PYPATH (':'-separated); no site import, no bytecode writing, UTF-8 mode.
 * The launcher leads its own process group and, when DM_PIDFILE is set, records its pid there, so the app can
 * stop it together with every tool it started (translator, SPIR-V tools) by signalling the group. */
#define _GNU_SOURCE
#include <Python.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void record_pid(void) {
    const char *path = getenv("DM_PIDFILE");
    if (!path || !*path) return;
    FILE *file = fopen(path, "w");
    if (!file) return;
    fprintf(file, "%d\n", (int)getpid());
    fclose(file);
}

static int add_path(PyConfig *config, const char *path) {
    wchar_t *wide = Py_DecodeLocale(path, NULL);
    if (!wide) return -1;
    PyStatus status = PyWideStringList_Append(&config->module_search_paths, wide);
    PyMem_RawFree(wide);
    return PyStatus_Exception(status) ? -1 : 0;
}

int main(int argc, char **argv) {
    setpgid(0, 0);
    record_pid();
    PyPreConfig preconfig;
    PyPreConfig_InitIsolatedConfig(&preconfig);
    preconfig.utf8_mode = 1;
    PyStatus status = Py_PreInitialize(&preconfig);
    if (PyStatus_Exception(status)) Py_ExitStatusException(status);
    PyConfig config;
    PyConfig_InitIsolatedConfig(&config);
    config.isolated = 0;   /* isolated mode forces safe_path; environment and user site stay disabled */
    config.parse_argv = 1;
    config.safe_path = 0;
    config.site_import = 0;
    config.write_bytecode = 0;
    config.module_search_paths_set = 1;
    status = PyConfig_SetBytesArgv(&config, argc, argv);
    if (PyStatus_Exception(status)) goto failed;
    const char *env = getenv("DM_PYPATH");
    if (!env || !*env) {
        fprintf(stderr, "DM_PYPATH is not set\n");
        PyConfig_Clear(&config);
        return 2;
    }
    char *copy = strdup(env);
    for (char *part = strtok(copy, ":"); part; part = strtok(NULL, ":")) {
        if (add_path(&config, part) != 0) { free(copy); status = PyStatus_NoMemory(); goto failed; }
    }
    free(copy);
    status = Py_InitializeFromConfig(&config);
    PyConfig_Clear(&config);
    if (PyStatus_Exception(status)) goto failed_no_clear;
    return Py_RunMain();
failed:
    PyConfig_Clear(&config);
failed_no_clear:
    if (PyStatus_IsExit(status)) return status.exitcode;
    Py_ExitStatusException(status);
}
