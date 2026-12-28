/* Keep these imports in the image loaded after AVXEmu activation. */
#include <pthread.h>
#include <signal.h>

int plugin_process(int how, const sigset_t *set, sigset_t *old) {
    return sigprocmask(how, set, old);
}

int plugin_thread(int how, const sigset_t *set, sigset_t *old) {
    return pthread_sigmask(how, set, old);
}
