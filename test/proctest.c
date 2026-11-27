#include "proclaunch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>

static void sleep_ms(int ms)
{
    Sleep((DWORD)ms);
}

#else
#include <time.h>
#include <errno.h>

static void sleep_ms(int ms)
{
    struct timespec req;

    req.tv_sec = ms / 1000;
    req.tv_nsec = (long)(ms % 1000) * 1000000L;

    while (nanosleep(&req, &req) == -1 && errno == EINTR) {
    }
}

#endif

static int passed = 0;
static int failed = 0;

static void report(const char *name, int ok)
{
    if (ok) {
        printf("[ OK ] %s\n", name);
        passed++;
    } else {
        printf("[FAIL] %s\n", name);
        failed++;
    }
}

int main(int argc, char *argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    if (argc >= 4 && strcmp(argv[1], "--child") == 0) {
        int code = atoi(argv[2]);
        int delay = atoi(argv[3]);

        if (argc >= 5 &&
            strcmp(argv[4], "hello big world") != 0) {
            return 90;
        }

        sleep_ms(delay);
        return code;
    }

    const char *self = argv[0];

    pl_process process;
    int code = -1;

    {
        const char *args[] = {
            self, "--child", "42", "1000", NULL
        };

        int ok = pl_start(args, &process) == 0;
        int iterations = 0;
        int done = 0;

        if (ok) {
            while (1) {
                int result = pl_poll(&process, &code);

                if (result == 1) {
                    done = 1;
                    break;
                }

                if (result == -1) {
                    ok = 0;
                    break;
                }

                iterations++;
                sleep_ms(100);
            }
        }

        report(
            "Background launch and poll",
            ok && done && iterations > 3 && code == 42
        );
    }

    {
        const char *args[] = {
            self, "--child", "7", "300", NULL
        };

        int ok = pl_start(args, &process) == 0;

        if (ok)
            ok = pl_wait(&process, &code) == 0;

        report("Wait and exit code 7", ok && code == 7);
    }

    {
        const char *args[] = {
            self, "--child", "0", "0",
            "hello big world", NULL
        };

        int ok = pl_start(args, &process) == 0;

        if (ok)
            ok = pl_wait(&process, &code) == 0;

        report(
            "Argument with spaces",
            ok && code == 0
        );
    }

    {
        const char *args[] = {
            "no_such_program_12345", NULL
        };

        int result = pl_start(args, &process);

        report("Nonexistent program", result == -1);
    }

    {
        const char *args[] = {
            self, "--child", "300", "0", NULL
        };

        int ok = pl_start(args, &process) == 0;

        if (ok)
            ok = pl_wait(&process, &code) == 0;

#ifdef _WIN32
        int expected = 300;
#else
        int expected = 44;
#endif

        report(
            "Exit code 300",
            ok && code == expected
        );
    }

    printf("\n-------------------------\n");
    printf("Passed: %d\n", passed);
    printf("Failed: %d\n", failed);

    return failed == 0 ? 0 : 1;
}
