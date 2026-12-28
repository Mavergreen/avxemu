/* Native Darwin supervisor. The linked child writes short checkpoints to fd 3. */
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <mach/mach_time.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
enum { checkpoint_fd = 3, timeout_ms = 5000 };
static mach_timebase_info_data_t scale;

static uint64_t monotonic_ms(void) {
    return (uint64_t)((long double)mach_absolute_time()*scale.numer/scale.denom/1000000);
}

static void check_spawn(int error) {
    if (error) errx(1, "mask-parent spawn failed (%s)", strerror(error));
}

static pid_t launch(char **command, int inherited, int *reader) {
    int channel[2];
    if (pipe(channel) || fcntl(channel[0], F_SETFL, O_NONBLOCK) < 0)
        err(1, "checkpoint pipe");

    posix_spawn_file_actions_t actions;
    check_spawn(posix_spawn_file_actions_init(&actions));
    check_spawn(posix_spawn_file_actions_addclose(&actions, channel[0]));
    if (channel[1] != checkpoint_fd) {
        check_spawn(posix_spawn_file_actions_adddup2(&actions, channel[1], checkpoint_fd));
        check_spawn(posix_spawn_file_actions_addclose(&actions, channel[1]));
    }

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGUSR1);
    if (inherited) sigaddset(&mask, SIGILL);
    posix_spawnattr_t attr;
    check_spawn(posix_spawnattr_init(&attr));
    check_spawn(posix_spawnattr_setsigmask(&attr, &mask));
    check_spawn(posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK));

    pid_t child;
    check_spawn(posix_spawn(&child, command[0], &actions, &attr, command, environ));
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&actions);
    close(channel[1]);
    *reader = channel[0];
    return child;
}

int main(int argc, char **argv) {
    int selftest = argc == 2 && !strcmp(argv[1], "--selftest");
    int clean = argc > 1 && !strcmp(argv[1], "--clean");
    if (argc <= 1 + clean)
        errx(1, "usage: mask-parent [--clean] CHILD [args...] | --selftest");
    if (argc == 2 && !strcmp(argv[1], "--stall")) {
        sigset_t mask;
        if (sigprocmask(SIG_SETMASK, NULL, &mask) ||
            !sigismember(&mask, SIGILL) || !sigismember(&mask, SIGUSR1))
            errx(1, "native control did not inherit both blocked signals");
        if (write(checkpoint_fd, "stall\n", 6) != 6) return 1;
        sleep(10);
        return 1;
    }

    char *control[] = {argv[0], "--stall", NULL};
    if (mach_timebase_info(&scale) != KERN_SUCCESS) errx(1, "no monotonic clock");
    int reader, status;
    pid_t child = launch(selftest ? control : argv + 1 + clean, !clean, &reader);
    uint64_t start = monotonic_ms();
    int expired = 0;
    char checkpoints[1024] = "";
    size_t used = 0;
    for (;;) {
        pid_t result = waitpid(child, &status, WNOHANG);
        if (result < 0 && errno != EINTR) err(1, "waitpid");
        /* Keep the tail, including writes just before exit. Bound draining even
         * if another process inherited the writer and keeps producing data. */
        for (int i = 0; i < 256; i++) {
            char chunk[sizeof checkpoints - 1];
            ssize_t n = read(reader, chunk, sizeof chunk);
            if (n <= 0) break;
            if (used + n > sizeof chunk) {
                size_t keep = sizeof chunk - n;
                memmove(checkpoints, checkpoints + used - keep, keep);
                used = keep;
            }
            memcpy(checkpoints + used, chunk, n);
            used += n;
            checkpoints[used] = '\0';
        }
        if (result == child) break;
        uint64_t elapsed = monotonic_ms() - start;
        if (!expired && elapsed >= timeout_ms) {
            expired = 1;
            if (kill(child, SIGKILL) && errno != ESRCH) err(1, "kill");
        } else if (expired && elapsed >= timeout_ms + 2000) {
            errx(1, "cannot reap %d after SIGKILL, checkpoints: %s", child, checkpoints);
        }
        usleep(10000);
    }
    close(reader);
    fprintf(stderr, "mask-parent pid %d after %llu ms%s, %s %d, checkpoints: %s\n",
            child, (unsigned long long)(monotonic_ms() - start),
            expired ? " (timeout)" : "", WIFEXITED(status) ? "exit" : "signal",
            WIFEXITED(status) ? WEXITSTATUS(status) : WTERMSIG(status),
            *checkpoints ? checkpoints : "(none)");
    if (selftest)
        return !(expired && WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL &&
                 !strcmp(checkpoints, "stall\n"));
    if (expired) return 124;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
