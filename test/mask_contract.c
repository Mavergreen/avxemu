#define _DARWIN_C_SOURCE
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef MASK_LINKED
#include "platform/loader.h"
#endif

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)

#ifdef MASK_MISSING
#include <dlfcn.h>
#include <mach-o/dyld.h>

/* Only this executable links the loader against a partial image list. */
const char *_dyld_get_image_name(uint32_t index) {
    /* Exercise calls arriving before the constructor publishes either target. */
    sigset_t process, thread;
    CHECK(avxemu_sigprocmask(SIG_SETMASK, NULL, &process) == 0);
    CHECK(avxemu_pthread_sigmask(SIG_SETMASK, NULL, &thread) == 0);
    CHECK(process == thread);
    Dl_info image;
    if (!dladdr(_dyld_get_image_header(index), &image)) return NULL;
    const char *missing = getenv("MASK_MISSING_KERNEL") ?
        "libsystem_kernel.dylib" : "libsystem_pthread.dylib";
    return strstr(image.dli_fname, missing) ? NULL : image.dli_fname;
}
#endif

typedef int (*mask_fn)(int, const sigset_t *, sigset_t *);

static void exercise(mask_fn call) {
    sigset_t saved, now, old, both, usr;
    CHECK(call(SIG_SETMASK, NULL, &saved) == 0);
    sigemptyset(&usr);
    sigaddset(&usr, SIGUSR1);
    both = usr;
    sigaddset(&both, SIGILL);
    const struct { int how; sigset_t input, expected; } cases[] = {
        { SIG_SETMASK, 0, 0 },
        { SIG_BLOCK, both, both },
        { SIG_UNBLOCK, usr, both ^ usr },
        { SIG_SETMASK, both, both },
        { -1, usr, both }
    };
    now = saved;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        sigset_t input = cases[i].input;
        old = 0;
        errno = EDOM;
        int rc = call(cases[i].how, &input, &old);
        int err = errno;
        CHECK(input == cases[i].input);
        if (cases[i].how != -1) CHECK(rc == 0 && old == now);
        else CHECK(rc != 0);
        errno = EDOM;
        CHECK(call(SIG_SETMASK, NULL, &now) == 0);
        int query_errno = errno;
        CHECK(now == cases[i].expected);
        printf("%d %d %d %x %x %d\n", cases[i].how, rc, err, old, now, query_errno);
    }
    CHECK(call(SIG_SETMASK, &saved, NULL) == 0);
}

int main(int argc, char **argv) {
    mask_fn process = sigprocmask, thread = pthread_sigmask;
#ifdef MASK_LINKED
    if (argc == 2 && !strcmp(argv[1], "wrapper")) {
        process = avxemu_sigprocmask;
        thread = avxemu_pthread_sigmask;
    } else if (argc == 2 && !strcmp(argv[1], "real")) {
        process = avxemu_real_sigprocmask;
        thread = avxemu_real_pthread_sigmask;
    } else
#endif
    CHECK(argc == 1);
    exercise(process);
    exercise(thread);
    return 0;
}
