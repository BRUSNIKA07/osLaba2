#include "proclaunch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    if (!(cond)) failures++; \
} while (0)

int main(int argc, char **argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    if (argc >= 4 && strcmp(argv[1], "--child") == 0) {
        sleep_ms(atoi(argv[3]));
        return atoi(argv[2]);
    }

    if (argc >= 3 && strcmp(argv[1], "--child-echo") == 0) {
        const char *expected = "hello \"big\" world\\";
        return (strcmp(argv[2], expected) == 0) ? 0 : 1;
    }

    const char *self = argv[0];

    {
        const char *a[] = { self, "--child", "42", "1000", NULL };
        pl_process p;
        int code = -1, iters = 0, r, ok;
        ok = (pl_start(a, &p) == 0);
        if (ok) {
            while ((r = pl_poll(&p, &code)) == 0) { sleep_ms(100); iters++; }
            if (r < 0) ok = 0;
        }
        CHECK(ok && iters > 3 && code == 42,
              "Родитель успел выполнить больше 3 итераций; код 42");
    }

    {
        const char *a[] = { self, "--child", "7", "300", NULL };
        pl_process p;
        int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0);
        CHECK(ok && code == 7, "Код 7");
    }

    {
        const char *arg = "hello \"big\" world\\";
        const char *a[] = { self, "--child-echo", arg, NULL };
        pl_process p;
        int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0);
        CHECK(ok && code == 0, "Ребёнок получил его без искажений");
    }

    {
        const char *a[] = { "no_such_program_12345", NULL };
        pl_process p;
        CHECK(pl_start(a, &p) != 0, "pl_start вернула -1");
    }

    {
        const char *a[] = { self, "--child", "300", "0", NULL };
        pl_process p;
        int code = -1;
        int ok = (pl_start(a, &p) == 0) && (pl_wait(&p, &code) == 0);
#ifdef _WIN32
        CHECK(ok && code == 300, "Linux: 44 (код 8-битный); Windows: 300");
#else
        CHECK(ok && code == 44, "Linux: 44 (код 8-битный); Windows: 300");
#endif
    }

    return failures == 0 ? 0 : 1;
}