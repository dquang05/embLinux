/** Multiplexed producer byte streams, validated incrementally through EOF. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int close_owned(int *fd) {
    if (*fd == -1) return 0;
    int value = *fd;
    *fd = -1; /* Linux close is not retried, even on error. */
    if (close(value) == -1) { perror("close"); return -1; }
    return 0;
}

static int process_policy(void) {
    struct sigaction a = {0};
    if (sigemptyset(&a.sa_mask) == -1) return -1;
    a.sa_handler = SIG_DFL;
    if (sigaction(SIGCHLD, &a, NULL) == -1) return -1;
    a.sa_handler = SIG_IGN;
    return sigaction(SIGPIPE, &a, NULL);
}

static int write_all(int fd, const void *data, size_t length) {
    const unsigned char *p = data;
    while (length) {
        ssize_t n = write(fd, p, length);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { if (n == 0) errno = EIO; perror("write"); return -1; }
        p += (size_t)n;
        length -= (size_t)n;
    }
    return 0;
}

/* Delay is for visible pacing, never publication or message framing. */
static int delay_ms(long ms) {
    struct timespec t = {ms / 1000, (ms % 1000) * 1000000L};
    while (nanosleep(&t, &t) == -1) {
        if (errno != EINTR) { perror("nanosleep"); return -1; }
    }
    return 0;
}

static int finish_child(pid_t *pid, int cancel) {
    if (*pid <= 0) return 0;
    int failed = 0, status;
    if (cancel && kill(*pid, SIGKILL) == -1 && errno != ESRCH) {
        perror("kill(owned child)"); failed = 1;
    }
    pid_t n;
    do { n = waitpid(*pid, &status, 0); } while (n == -1 && errno == EINTR);
    if (n == -1) { perror("waitpid"); return -1; }
    *pid = -1;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Owned child did not exit successfully\n");
        failed = 1;
    }
    return failed ? -1 : 0;
}

static int nonblocking(int fd) {
    int f = fcntl(fd, F_GETFL);
    return f == -1 ? -1 : fcntl(fd, F_SETFL, f | O_NONBLOCK);
}
#include <sys/select.h>

#define PRODUCERS 2

int main(void) {
    int pipes[PRODUCERS][2];
    pid_t children[PRODUCERS];
    size_t used[PRODUCERS] = {0};
    const char *payload[PRODUCERS] = {"Producer 1 payload", "Producer 2 payload"};
    int result = EXIT_FAILURE;
    for (int i = 0; i < PRODUCERS; ++i) {
        pipes[i][0] = pipes[i][1] = -1;
        children[i] = -1;
    }
    if (process_policy() == -1) { perror("signal policy"); goto cleanup; }
    for (int i = 0; i < PRODUCERS; ++i) {
        if (pipe(pipes[i]) == -1) { perror("pipe"); goto cleanup; }
        if (pipes[i][0] < 0 || pipes[i][0] >= FD_SETSIZE) {
            fprintf(stderr, "Descriptor outside FD_SETSIZE; refusing FD_SET\n"); goto cleanup;
        }
        if (nonblocking(pipes[i][0]) == -1) { perror("fcntl"); goto cleanup; }
    }
    if (fflush(stdout) == EOF) { perror("fflush"); goto cleanup; }
    for (int i = 0; i < PRODUCERS; ++i) {
        children[i] = fork();
        if (children[i] == -1) { perror("fork"); goto cleanup; }
        if (children[i] == 0) {
            int failed = 0;
            for (int j = 0; j < PRODUCERS; ++j) {
                if (close_owned(&pipes[j][0]) == -1) failed = 1;
                if (j != i && close_owned(&pipes[j][1]) == -1) failed = 1;
            }
            long pacing = i == 0 ? 100 : 1800;
            if (!failed && (delay_ms(pacing) == -1 ||
                write_all(pipes[i][1], payload[i], strlen(payload[i])) == -1)) failed = 1;
            if (close_owned(&pipes[i][1]) == -1) failed = 1;
            _exit(failed ? 1 : 0);
        }
    }
    for (int i = 0; i < PRODUCERS; ++i) {
        if (close_owned(&pipes[i][1]) == -1) goto cleanup;
    }
    struct timespec start, now;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) { perror("clock_gettime"); goto cleanup; }
    int active = PRODUCERS;
    while (active) {
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) { perror("clock_gettime"); goto cleanup; }
        if ((double)(now.tv_sec-start.tv_sec) + (double)(now.tv_nsec-start.tv_nsec)/1e9 >= 5.0) {
            fprintf(stderr, "Producer stream budget expired\n"); goto cleanup;
        }
        fd_set ready_set;
        FD_ZERO(&ready_set);
        int maximum = -1;
        for (int i = 0; i < PRODUCERS; ++i) {
            if (pipes[i][0] == -1) continue;
            if (pipes[i][0] < 0 || pipes[i][0] >= FD_SETSIZE) {
                fprintf(stderr, "Descriptor outside FD_SETSIZE\n"); goto cleanup;
            }
            FD_SET(pipes[i][0], &ready_set);
            if (pipes[i][0] > maximum) maximum = pipes[i][0];
        }
        /* Per-iteration idle timeout; separate five-second laboratory budget. */
        struct timeval timeout = {1, 500000};
        int ready = select(maximum+1, &ready_set, NULL, NULL, &timeout);
        if (ready == -1 && errno == EINTR) continue;
        if (ready == -1) { perror("select"); goto cleanup; }
        if (ready == 0) { printf("select idle timeout\n"); continue; }
        for (int i = 0; i < PRODUCERS; ++i) {
            if (pipes[i][0] == -1 || !FD_ISSET(pipes[i][0], &ready_set)) continue;
            for (;;) {
                unsigned char buf[128];
                ssize_t n = read(pipes[i][0], buf, sizeof(buf));
                if (n > 0) {
                    size_t expected = strlen(payload[i]);
                    if ((size_t)n > expected-used[i] || memcmp(buf, payload[i]+used[i], (size_t)n) != 0) {
                        fprintf(stderr, "Producer payload mismatch/extra bytes\n"); goto cleanup;
                    }
                    used[i] += (size_t)n;
                } else if (n == 0) {
                    if (used[i] != strlen(payload[i])) {
                        fprintf(stderr, "Premature producer EOF\n"); goto cleanup;
                    }
                    if (close_owned(&pipes[i][0]) == -1) goto cleanup;
                    --active;
                    printf("Producer %d: verified %zu bytes and EOF\n", i+1, used[i]);
                    break;
                } else if (errno == EINTR) {
                    break; /* Recheck the outer progress budget. */
                } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break; /* Keep descriptor active even if HUP was also observed. */
                } else { perror("read"); goto cleanup; }
            }
        }
    }
    for (int i = 0; i < PRODUCERS; ++i) {
        if (finish_child(&children[i], 0) == -1) goto cleanup;
    }
    result = EXIT_SUCCESS;
cleanup:
    for (int i = 0; i < PRODUCERS; ++i) {
        if (close_owned(&pipes[i][0]) == -1) result = EXIT_FAILURE;
        if (close_owned(&pipes[i][1]) == -1) result = EXIT_FAILURE;
    }
    for (int i = 0; i < PRODUCERS; ++i) {
        if (finish_child(&children[i], 1) == -1) result = EXIT_FAILURE;
    }
    if (result == EXIT_SUCCESS) printf("select demo completed successfully.\n");
    return result;
}
