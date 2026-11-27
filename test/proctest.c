#include "proclaunch.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
  #include <windows.h>
#else
  #include <time.h>
#endif

static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
#endif
}

static int failures = 0;
#define CHECK(cond, name) do { \
    printf("[%s] %s\n", (cond) ? " OK " : "FAIL", name); \
    if (!(cond)) failures++; } while (0)

int main(int argc, char **argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    if (argc >= 4 && strcmp(argv[1], "--child") == 0) {
        sleep_ms(atoi(argv[3]));
        return atoi(argv[2]);
    }

    const char *self = argv[0];

    {
        const char *a[] = { self, "--child", "42", "1000", NULL };
        pl_process p; int code = -1;
        int ok = (pl_start(a, &p) == 0);
        int iters = 0;
        if (ok) {
            while (pl_poll(&p, &code) == 0) { sleep_ms(100); iters++; }
        }
        CHECK(ok && iters > 3 && code == 42, "test1: фон + poll, код 42");
    }

    {
        const char *a[] = { self, "--child", "7", "300", NULL };
        pl_process p; int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0);
        CHECK(ok && code == 7, "test2: wait, код 7");
    }

    {
        const char *arg = "hello \"big\" world\\";
        const char *a[] = { self, "--child", "0", "0", arg, NULL };
        pl_process p; int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0);
        CHECK(ok && code == 0, "test3: аргумент с пробелами/кавычками");
    }

    {
        const char *a[] = { "no_such_program_12345", NULL };
        pl_process p;
        CHECK(pl_start(a, &p) != 0, "test4: запуск несуществующей - ошибка");
    }

    {
        const char *a[] = { self, "--child", "300", "0", NULL };
        pl_process p; int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0);
#ifdef _WIN32
        CHECK(ok && code == 300, "test5: код 300 (Windows)");
#else
        CHECK(ok && code == 44, "test5: код 300 -> 44 (Linux)");
#endif
    }

    return failures == 0 ? 0 : 1;
}