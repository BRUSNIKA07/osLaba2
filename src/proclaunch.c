#include "proclaunch.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32

#include <windows.h>

static char *build_cmdline(const char *const argv[])
{
    size_t cap = 256, len = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;

    for (int i = 0; argv[i]; ++i) {
        const char *s = argv[i];

        if (i) {
            if (len + 1 >= cap) { cap *= 2; buf = realloc(buf, cap); if (!buf) return NULL; }
            buf[len++] = ' ';
        }

        int need_quotes = (*s == '\0');
        for (const char *p = s; *p; ++p)
            if (*p == ' ' || *p == '\t' || *p == '"') { need_quotes = 1; break; }

        if (need_quotes) {
            if (len + 1 >= cap) { cap *= 2; buf = realloc(buf, cap); if (!buf) return NULL; }
            buf[len++] = '"';
        }

        size_t bs = 0;
        for (const char *p = s; *p; ++p) {
            if (*p == '\\') { bs++; continue; }
            if (*p == '"') {
                size_t need = bs * 2 + 2;
                while (len + need >= cap) { cap *= 2; buf = realloc(buf, cap); if (!buf) return NULL; }
                for (size_t k = 0; k < bs * 2 + 1; ++k) buf[len++] = '\\';
                buf[len++] = '"';
                bs = 0;
            } else {
                if (len + bs + 1 >= cap) { cap *= 2; buf = realloc(buf, cap); if (!buf) return NULL; }
                while (bs--) buf[len++] = '\\';
                buf[len++] = *p;
                bs = 0;
            }
        }

        if (need_quotes) {
            size_t need = bs * 2 + 1;
            while (len + need >= cap) { cap *= 2; buf = realloc(buf, cap); if (!buf) return NULL; }
            for (size_t k = 0; k < bs * 2; ++k) buf[len++] = '\\';
            buf[len++] = '"';
        } else {
            if (len + bs >= cap) { while (len + bs >= cap) cap *= 2; buf = realloc(buf, cap); if (!buf) return NULL; }
            while (bs--) buf[len++] = '\\';
        }
    }

    if (len + 1 >= cap) { cap = len + 1; buf = realloc(buf, cap); if (!buf) return NULL; }
    buf[len] = '\0';
    return buf;
}

int pl_start(const char *const argv[], pl_process *proc)
{
    char *cmd = build_cmdline(argv);
    if (!cmd) return -1;

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof si);
    si.cb = sizeof si;

    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        free(cmd);
        return -1;
    }
    free(cmd);

    CloseHandle(pi.hThread);
    proc->handle = (intptr_t)pi.hProcess;
    proc->pid = (long)pi.dwProcessId;
    return 0;
}

int pl_wait(pl_process *proc, int *exit_code)
{
    HANDLE h = (HANDLE)proc->handle;
    if (WaitForSingleObject(h, INFINITE) != WAIT_OBJECT_0) return -1;

    DWORD code;
    if (!GetExitCodeProcess(h, &code)) return -1;

    CloseHandle(h);
    proc->handle = 0;

    if (exit_code) *exit_code = (int)code;
    return 0;
}

int pl_poll(pl_process *proc, int *exit_code)
{
    HANDLE h = (HANDLE)proc->handle;
    DWORD r = WaitForSingleObject(h, 0);

    if (r == WAIT_TIMEOUT) return 0;
    if (r != WAIT_OBJECT_0) return -1;

    DWORD code;
    if (!GetExitCodeProcess(h, &code)) return -1;

    CloseHandle(h);
    proc->handle = 0;

    if (exit_code) *exit_code = (int)code;
    return 1;
}

#else

#include <unistd.h>
#include <sys/wait.h>
#include <spawn.h>
#include <errno.h>

extern char **environ;

int pl_start(const char *const argv[], pl_process *proc)
{
    pid_t pid;
    int rc = posix_spawnp(&pid, argv[0], NULL, NULL, (char *const *)argv, environ);
    if (rc != 0) return -1;

    proc->pid = (long)pid;
    proc->handle = 0;
    return 0;
}

int pl_wait(pl_process *proc, int *exit_code)
{
    int st;
    pid_t r;
    do {
        r = waitpid((pid_t)proc->pid, &st, 0);
    } while (r < 0 && errno == EINTR);
    if (r < 0) return -1;

    if (WIFEXITED(st))        *exit_code = WEXITSTATUS(st);
    else if (WIFSIGNALED(st)) *exit_code = 128 + WTERMSIG(st);
    else                      *exit_code = -1;

    proc->pid = 0;
    return 0;
}

int pl_poll(pl_process *proc, int *exit_code)
{
    int st;
    pid_t r = waitpid((pid_t)proc->pid, &st, WNOHANG);
    if (r < 0) return -1;
    if (r == 0) return 0;

    if (WIFEXITED(st))        *exit_code = WEXITSTATUS(st);
    else if (WIFSIGNALED(st)) *exit_code = 128 + WTERMSIG(st);
    else                      *exit_code = -1;

    proc->pid = 0;
    return 1;
}

#endif