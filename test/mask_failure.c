/* This executable owns the loader and runs its constructor in capable mode.
 * Replace the resolved thread mask call only for explicit activation. */
#include "platform/darwin/loader.c"

extern void avxemu_force_install(void);
static mask_fn native_thread;

static int fail_unblock(int how, const sigset_t *set, sigset_t *old) {
    if (how == SIG_UNBLOCK && set && sigismember(set, SIGILL)) return EINVAL;
    return native_thread(how, set, old);
}

int main(void) {
    native_thread = genuine_pthread_sigmask;
    if (!native_thread) return 1;
    genuine_pthread_sigmask = fail_unblock;
    avxemu_force_install();
    return 1;
}
