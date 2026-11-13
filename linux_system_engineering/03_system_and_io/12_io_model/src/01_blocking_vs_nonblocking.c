/** Blocking and nonblocking pipe reads with an explicit phase handshake. */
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
#include <poll.h>

int main(void) {
    int data[2] = {-1, -1}, ack[2] = {-1, -1};
    pid_t child = -1;
    int result = EXIT_FAILURE;
    const char first[] = "Blocking phase payload";
    unsigned char second[256];
    memset(second, 'A', 128);
    memset(second + 128, 'B', 128);
    if (process_policy() == -1) { perror("signal policy"); goto cleanup; }
    if (pipe(data) == -1 || pipe(ack) == -1) { perror("pipe"); goto cleanup; }
    printf("Demo 01: blocking read, fcntl and coordinated EAGAIN\n");
    if (fflush(stdout) == EOF) { perror("fflush"); goto cleanup; }
    child = fork();
    if (child == -1) { perror("fork"); goto cleanup; }
    if (child == 0) {
        int failed = 0;
        if (close_owned(&data[0]) == -1 || close_owned(&ack[1]) == -1) _exit(1);
        if (delay_ms(50) == -1 || write_all(data[1], first, sizeof(first)-1) == -1) _exit(1);
        unsigned char token;
        ssize_t n;
        do { n = read(ack[0], &token, 1); } while (n == -1 && errno == EINTR);
        if (n != 1 || token != 'G') _exit(1);
        if (close_owned(&ack[0]) == -1) failed = 1;
        /* Two writes may arrive as one read or many; their boundaries are irrelevant. */
        if (!failed && (write_all(data[1], second, 128) == -1 ||
                        write_all(data[1], second + 128, 128) == -1)) failed = 1;
        if (close_owned(&data[1]) == -1) failed = 1;
        _exit(failed ? 1 : 0);
    }
    if (close_owned(&data[1]) == -1 || close_owned(&ack[0]) == -1) goto cleanup;
    size_t used = 0;
    while (used < sizeof(first)-1) {
        unsigned char buf[128];
        size_t left = sizeof(first)-1-used;
        ssize_t n = read(data[0], buf, left);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { fprintf(stderr, "Blocking phase read failed/premature EOF\n"); goto cleanup; }
        if (memcmp(buf, first + used, (size_t)n) != 0) {
            fprintf(stderr, "Blocking phase payload mismatch\n"); goto cleanup;
        }
        used += (size_t)n;
    }
    printf("Blocking mode: verified %zu bytes (a read need not be a message).\n", used);
    if (nonblocking(data[0]) == -1) { perror("fcntl"); goto cleanup; }
    unsigned char buf[128];
    ssize_t n;
    do { n = read(data[0], buf, sizeof(buf)); } while (n == -1 && errno == EINTR);
    /* The writer waits for G, with its write end open: this probe must see EAGAIN. */
    if (n != -1 || (errno != EAGAIN && errno != EWOULDBLOCK)) {
        fprintf(stderr, "Unexpected data/EOF/error before phase permission\n"); goto cleanup;
    }
    printf("Nonblocking mode: expected EAGAIN while writer awaits permission.\n");
    if (write_all(ack[1], "G", 1) == -1 || close_owned(&ack[1]) == -1) goto cleanup;
    struct timespec start, now;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) { perror("clock_gettime"); goto cleanup; }
    used = 0;
    for (;;) {
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) { perror("clock_gettime"); goto cleanup; }
        if ((double)(now.tv_sec-start.tv_sec) + (double)(now.tv_nsec-start.tv_nsec)/1e9 >= 5.0) {
            fprintf(stderr, "Nonblocking phase budget expired\n"); goto cleanup;
        }
        n = read(data[0], buf, sizeof(buf));
        if (n > 0) {
            if ((size_t)n > sizeof(second)-used || memcmp(buf, second+used, (size_t)n) != 0) {
                fprintf(stderr, "Nonblocking phase payload mismatch/extra bytes\n"); goto cleanup;
            }
            used += (size_t)n;
        } else if (n == 0) {
            if (used != sizeof(second)) { fprintf(stderr, "Premature phase EOF\n"); goto cleanup; }
            break;
        } else if (errno == EINTR) {
            continue;
        } else if (errno == EAGAIN || errno == EWOULDBLOCK) {
            struct pollfd p = {data[0], POLLIN, 0};
            int ready = poll(&p, 1, 100);
            if (ready == -1 && errno == EINTR) continue;
            if (ready == -1 || (p.revents & (POLLERR|POLLNVAL))) {
                fprintf(stderr, "Phase readiness failure\n"); goto cleanup;
            }
        } else { perror("read"); goto cleanup; }
    }
    printf("Nonblocking mode: verified %zu bytes in two logical blocks, then EOF.\n", used);
    if (finish_child(&child, 0) == -1) goto cleanup;
    result = EXIT_SUCCESS;
cleanup:
    for (int i = 0; i < 2; ++i) {
        if (close_owned(&data[i]) == -1) result = EXIT_FAILURE;
        if (close_owned(&ack[i]) == -1) result = EXIT_FAILURE;
    }
    if (finish_child(&child, 1) == -1) result = EXIT_FAILURE;
    if (result == EXIT_SUCCESS) printf("Demo 01 completed successfully.\n");
    return result;
}
