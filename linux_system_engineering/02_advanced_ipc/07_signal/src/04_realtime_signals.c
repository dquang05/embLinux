#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void)
{
    /* SIGRTMIN can be evaluated at runtime, especially with glibc. */
    int test_signal = SIGRTMIN;
    if (test_signal >= SIGRTMAX) {
        fputs("No usable SIGRTMIN + 1 signal\n", stderr);
        return EXIT_FAILURE;
    }
    ++test_signal;
    sigset_t set, pending;
    if (sigemptyset(&set) == -1 || sigaddset(&set, test_signal) == -1 ||
        sigprocmask(SIG_BLOCK, &set, NULL) == -1 ||
        sigpending(&pending) == -1) {
        perror("block realtime signal");
        return EXIT_FAILURE;
    }
    int already_pending = sigismember(&pending, test_signal);
    if (already_pending != 0) {
        fputs("Selected signal already pending, or pending-set query failed\n", stderr);
        return EXIT_FAILURE;
    }
    /* Override inherited ignore dispositions so queueing/reaping works.
     * The selected realtime signal stays blocked through process exit. */
    struct sigaction sa = {0};
    sa.sa_handler = SIG_DFL;
    if (sigemptyset(&sa.sa_mask) == -1 ||
        sigaction(test_signal, &sa, NULL) == -1 ||
        sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("signal disposition setup");
        return EXIT_FAILURE;
    }
    pid_t parent_pid = getpid();
    if (printf("[PARENT] PID %jd: queue five payloads on signal %d.\n",
               (intmax_t)parent_pid, test_signal) < 0 || fflush(stdout) == EOF) {
        fputs("pre-fork stdout failed\n", stderr);
        return EXIT_FAILURE;
    }
    pid_t child_pid = fork();
    if (child_pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }
    if (child_pid == 0) {
        /* A cached intended PID avoids retargeting getppid() after adoption.
         * It is not protection against arbitrary parent death and PID reuse. */
        for (int i = 1; i <= 5; ++i) {
            union sigval value = {.sival_int = i * 100};
            if (sigqueue(parent_pid, test_signal, value) == -1) {
                /* EAGAIN can mean the user's queued-signal limit was reached.
                 * Parent checks this failure before waiting for any payload. */
                perror("sigqueue");
                _exit(EXIT_FAILURE);
            }
        }
        /* No child stdio output or copied buffered data needs flushing. */
        _exit(EXIT_SUCCESS);
    }
    int status;
    pid_t waited;
    do {
        waited = waitpid(child_pid, &status, 0);
    } while (waited == -1 && errno == EINTR);
    if (waited == -1) {
        perror("waitpid sender");
        return EXIT_FAILURE;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fputs("Sender failed; not waiting for missing payloads.\n", stderr);
        return EXIT_FAILURE;
    }
    puts("[PARENT] Sender reaped successfully; accepting queued signals.");
    /* No timing assumption: all five sends succeeded, no handler consumes
     * them, and this single thread is the only receiver. No outside senders
     * should use this test signal during the demonstration. */
    for (int i = 1; i <= 5; ++i) {
        siginfo_t info;
        int received;
        do {
            received = sigwaitinfo(&set, &info);
        } while (received == -1 && errno == EINTR);
        if (received == -1) {
            perror("sigwaitinfo");
            return EXIT_FAILURE;
        }
        if (received != test_signal || info.si_code != SI_QUEUE ||
            info.si_pid != child_pid || info.si_value.sival_int != i * 100) {
            fputs("Unexpected sender, signal or payload order\n", stderr);
            return EXIT_FAILURE;
        }
        if (printf("[SYNC] sender=%jd signal=%d payload=%d\n",
                   (intmax_t)info.si_pid, received, info.si_value.sival_int) < 0) {
            fputs("stdout failed\n", stderr);
            return EXIT_FAILURE;
        }
    }
    puts("[PARENT] Done.");
    return fflush(stdout) == EOF || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
