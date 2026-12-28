/* Run only under mask-parent, which supplies the initial mask and watchdog. */
#define _DARWIN_C_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #expr); exit(1); \
} } while (0)
#define STEP(label) CHECK(write(3, label "\n", sizeof(label)) == sizeof(label))

typedef int (*mask_fn)(int, const sigset_t *, sigset_t *);
extern unsigned run_site(unsigned);
static sigset_t usr, both;

static sigset_t current(void) {
    sigset_t now;
    CHECK(pthread_sigmask(SIG_SETMASK, NULL, &now) == 0);
    return now;
}

static void progress(void) {
    STEP("trap");
    unsigned zero = run_site(0), eight = run_site(8);
    CHECK(zero == 32 && eight == 3);
    fprintf(stderr, "site(0)=%u site(8)=%u mask=%x\n", zero, eight, current());
    CHECK(current() == usr);
}

static void exercise(mask_fn call) {
    CHECK(call != NULL);
    sigset_t other = 0;
    sigaddset(&other, SIGUSR2);
    for (int block = 0; block < 2; ++block) {
        sigset_t input = both, old;
        CHECK(pthread_sigmask(SIG_SETMASK, &other, NULL) == 0);
        if (block) STEP("BLOCK");
        else STEP("SETMASK");
        errno = EDOM;
        CHECK(call(block ? SIG_BLOCK : SIG_SETMASK, &input, &old) == 0);
        CHECK(errno == EDOM && input == both && old == other);
        sigset_t expected = block ? (usr | other) : usr;
        CHECK(current() == expected);
        CHECK(call(SIG_UNBLOCK, &other, &old) == 0 && old == expected);
        CHECK(current() == usr);
        progress();
    }
}

static void *worker(void *unused) {
    (void)unused;
    CHECK(current() == usr);
    STEP("sigprocmask");
    exercise(sigprocmask);
    STEP("pthread_sigmask");
    exercise(pthread_sigmask);
    return NULL;
}

static volatile sig_atomic_t chained;
static void callback(int sig) {
    sigset_t now;
    chained = sig == SIGILL && !pthread_sigmask(SIG_SETMASK, NULL, &now)
              && sigismember(&now, SIGILL) && sigismember(&now, SIGUSR1);
}

/* Compare return values, errno and output against an unlinked reference. */
static void errors(mask_fn call) {
    int ops[] = {SIG_BLOCK, SIG_SETMASK, -1};
    for (int i = 0; i < 3; i++) {
        sigset_t old = 0;
        errno = EDOM;
        int rc = call(ops[i], i == 2 ? &both : (const sigset_t *)1, &old);
        int err = errno;
        CHECK(rc != 0 && current() == usr);
        printf("%d %d %d %x\n", ops[i], rc, err, old);
    }
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    sigaddset(&usr, SIGUSR1);
    both = usr;
    sigaddset(&both, SIGILL);
    STEP("startup");
    fprintf(stderr, "initial mask=%x\n", current());
    CHECK(current() == usr);
    if (!strcmp(argv[1], "errors")) {
        errors(sigprocmask);
        errors(pthread_sigmask);
        return 0;
    }
    const unsigned char *site = (const unsigned char *)run_site + 2;
    fprintf(stderr, "site=%02x %02x %02x %02x\n", site[0], site[1], site[2], site[3]);
    CHECK(!memcmp(site, "\xf0\x0f\xbc\xc6", 4));
    if (!strcmp(argv[1], "inherited")) {
        progress();
    } else if (!strcmp(argv[1], "active")) {
        worker(NULL);
        STEP("worker");
        pthread_t thread;
        CHECK(!pthread_create(&thread, NULL, worker, NULL));
        CHECK(!pthread_join(thread, NULL));
        STEP("chain");
        struct sigaction action;
        memset(&action, 0, sizeof action);
        action.sa_handler = callback;
        CHECK(!sigaction(SIGILL, &action, NULL));
        CHECK(!raise(SIGILL));
        CHECK(chained && current() == usr);
    } else {
        STEP("dlopen");
        void *image = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
        if (!image) fprintf(stderr, "%s\n", dlerror());
        CHECK(image != NULL);
        STEP("plugin_process");
        exercise((mask_fn)dlsym(image, "plugin_process"));
        STEP("plugin_thread");
        exercise((mask_fn)dlsym(image, "plugin_thread"));
        CHECK(!dlclose(image));
    }
    STEP("done");
    return 0;
}
