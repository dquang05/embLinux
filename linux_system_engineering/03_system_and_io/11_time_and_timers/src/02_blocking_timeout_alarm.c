/** One-shot alarm with atomic signal-aware waiting and nonblocking pipe reads.
 * Single-threaded standalone demo; no outside sender uses SIGALRM.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t alarm_seen;

static void on_alarm(int sig) {
    (void)sig;
    alarm_seen = 1; /* No library call, output or errno modification. */
}

/* SIGALRM stays blocked except during pselect's atomic mask-and-wait.
 * -2 = alarm notification, -1 = failure, >= 0 = read result (0 is EOF).
 * The deadline is a separate laboratory watchdog, not an alarm substitute.
 */
static ssize_t wait_read(int fd, void *buf, size_t size,
                         const sigset_t *wait_mask,
                         const struct timespec *deadline) {
    for (;;) {
        struct timespec now, remaining;
        if (alarm_seen) return -2;
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) return -1;
        remaining.tv_sec = deadline->tv_sec - now.tv_sec;
        remaining.tv_nsec = deadline->tv_nsec - now.tv_nsec;
        if (remaining.tv_nsec < 0) {
            remaining.tv_sec--;
            remaining.tv_nsec += 1000000000L;
        }
        if (remaining.tv_sec < 0 ||
            (remaining.tv_sec == 0 && remaining.tv_nsec == 0)) {
            errno = ETIMEDOUT; /* Alarm notification failed to arrive in budget. */
            return -1;
        }
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(fd, &ready);
        int n = pselect(fd + 1, &ready, NULL, NULL, &remaining, wait_mask);
        if (n == -1) {
            if (errno == EINTR) continue; /* Check flag; unrelated EINTR retries. */
            return -1;
        }
        if (alarm_seen) return -2;
        if (n == 0) continue; /* Recheck the monotonic budget. */
        if (!FD_ISSET(fd, &ready)) {
            errno = EIO;
            return -1;
        }
        ssize_t got = read(fd, buf, size);
        if (got == -1 && (errno == EINTR || errno == EAGAIN)) continue;
        return got; /* Nonblocking read cannot stall after readiness. */
    }
}

/* With the one-shot alarm cancelled and its signal blocked, discard a late
 * owned notification before resetting state or restoring the old disposition.
 */
static int cancel_alarm(const sigset_t *set) {
    const struct timespec zero = {0, 0};
    alarm(0);
    int s = sigtimedwait(set, NULL, &zero);
    if (s == SIGALRM || (s == -1 && errno == EAGAIN)) return 0;
    perror("sigtimedwait(alarm cleanup)");
    return -1;
}

int main(void) {
    int result = EXIT_FAILURE, pipefd[2] = {-1, -1};
    int action_set = 0, restore_safe = 1;
    sigset_t set, old_mask, wait_mask, pending;
    struct sigaction action = {0}, old_action;
    if (sigemptyset(&set) == -1 || sigaddset(&set, SIGALRM) == -1 ||
        sigprocmask(SIG_BLOCK, &set, &old_mask) == -1) {
        perror("SIGALRM mask setup");
        return EXIT_FAILURE;
    }
    if (sigpending(&pending) == -1) {
        perror("sigpending");
        goto cleanup;
    }
    if (sigismember(&pending, SIGALRM) != 0) {
        fprintf(stderr, "SIGALRM already pending; refusing to consume it\n");
        goto cleanup;
    }
    action.sa_handler = on_alarm;
    action.sa_flags = 0; /* pselect interruption does not rely on SA_RESTART. */
    if (sigemptyset(&action.sa_mask) == -1 ||
        sigaction(SIGALRM, &action, &old_action) == -1) {
        perror("sigaction(SIGALRM)");
        goto cleanup;
    }
    action_set = 1;
    wait_mask = old_mask;
    if (sigdelset(&wait_mask, SIGALRM) == -1 || pipe(pipefd) == -1) {
        perror("wait mask/pipe");
        goto cleanup;
    }
    if (pipefd[0] >= FD_SETSIZE) {
        fprintf(stderr, "Pipe descriptor exceeds pselect fd_set capacity\n");
        goto cleanup;
    }
    int flags = fcntl(pipefd[0], F_GETFL);
    if (flags == -1 || fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK) == -1) {
        perror("fcntl(O_NONBLOCK)");
        goto cleanup;
    }

    printf("Demo 02: alarm, SIGALRM and atomic pselect waiting\n");
    for (int scenario = 0; scenario < 2; ++scenario) {
        const char payload[] = "Hello Embedded Linux Timer!";
        char buf[sizeof(payload)];
        size_t used = 0;
        struct timespec deadline;
        if (scenario == 1) {
            /* Small owned-pipe payload fits PIPE_BUF; require the full write. */
            ssize_t sent = write(pipefd[1], payload, sizeof(payload));
            if (sent != (ssize_t)sizeof(payload)) {
                if (sent == -1) perror("write(pipe)");
                else fprintf(stderr, "Unexpected short pipe write\n");
                goto cleanup;
            }
        }
        if (clock_gettime(CLOCK_MONOTONIC, &deadline) == -1) {
            perror("clock_gettime");
            goto cleanup;
        }
        deadline.tv_sec += 3; /* Short demo budget, recomputed after EINTR. */
        alarm_seen = 0;
        alarm(scenario == 0 ? 1 : 2);
        do {
            ssize_t n = wait_read(pipefd[0], buf + used, sizeof(buf) - used,
                                  &wait_mask, &deadline);
            if (n == -2 && scenario == 0) break; /* Expected demo outcome. */
            if (n < 0) {
                if (n == -2) fprintf(stderr, "Unexpected alarm before payload\n");
                else perror("wait/read(pipe)");
                goto cleanup;
            }
            if (n == 0) {
                fprintf(stderr, "Unexpected pipe EOF\n");
                goto cleanup;
            }
            if (scenario == 0) {
                fprintf(stderr, "Unexpected data in empty-pipe scenario\n");
                goto cleanup;
            }
            used += (size_t)n;
        } while (used < sizeof(buf));
        if (cancel_alarm(&set) == -1) {
            restore_safe = 0;
            goto cleanup;
        }
        if (scenario == 0) {
            printf("Case A: expected SIGALRM timeout recognized\n");
        } else {
            if (memcmp(buf, payload, sizeof(payload)) != 0) {
                fprintf(stderr, "Unexpected pipe payload\n");
                goto cleanup;
            }
            printf("Case B: verified %zu bytes before timeout; alarm disarmed\n",
                   used);
        }
    }
    result = EXIT_SUCCESS;

cleanup:
    if (action_set && cancel_alarm(&set) == -1) {
        result = EXIT_FAILURE;
        restore_safe = 0;
    }
    for (int i = 0; i < 2; ++i) {
        if (pipefd[i] != -1 && close(pipefd[i]) == -1) {
            perror("close(pipe)");
            result = EXIT_FAILURE; /* Linux close is not retried. */
        }
    }
    if (action_set && sigaction(SIGALRM, &old_action, NULL) == -1) {
        perror("restore SIGALRM disposition");
        result = EXIT_FAILURE;
    }
    if (restore_safe) {
        if (sigprocmask(SIG_SETMASK, &old_mask, NULL) == -1) {
            perror("restore signal mask");
            result = EXIT_FAILURE;
        }
    } else {
        fprintf(stderr, "Cleanup uncertain; SIGALRM remains blocked until exit\n");
    }
    if (result == EXIT_SUCCESS) printf("Demo 02 completed successfully.\n");
    return result;
}
