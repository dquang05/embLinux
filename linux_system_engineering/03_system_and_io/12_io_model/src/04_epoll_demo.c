/** Fixed-byte LT/ET comparison; readiness does not delimit application messages. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

static int close_owned(int *fd) {
    if (*fd == -1) return 0;
    int value = *fd;
    *fd = -1;
    if (close(value) == -1) { perror("close"); return -1; }
    return 0; /* Linux: never retry close. */
}

static int write_all(int fd, const char *p, size_t left) {
    while (left) {
        ssize_t n = write(fd, p, left);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { if (n == 0) errno = EIO; perror("write"); return -1; }
        p += (size_t)n;
        left -= (size_t)n;
    }
    return 0;
}

/* Timeout is relative per attempt; this finite demo is externally supervised. */
static int wait_event(int epfd, int pipefd, int timeout_ms) {
    struct epoll_event event;
    int n;
    do { n = epoll_wait(epfd, &event, 1, timeout_ms); } while (n == -1 && errno == EINTR);
    if (n == -1) { perror("epoll_wait"); return -1; }
    if (n == 0) return 0;
    if (event.data.fd != pipefd || !(event.events & EPOLLIN) ||
        (event.events & (EPOLLERR|EPOLLHUP))) {
        fprintf(stderr, "Unexpected epoll event\n"); return -1;
    }
    return 1;
}

/* Read exactly the first four bytes, accepting short reads without indexing n. */
static int first_four(int fd, const char *expected) {
    unsigned char buf[4];
    size_t used = 0;
    while (used < sizeof(buf)) {
        ssize_t n = read(fd, buf + used, sizeof(buf)-used);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { fprintf(stderr, "First-four read failed/premature EOF\n"); return -1; }
        used += (size_t)n;
    }
    if (memcmp(buf, expected, sizeof(buf)) != 0) {
        fprintf(stderr, "First-four payload mismatch\n"); return -1;
    }
    printf("Verified first four bytes; six expected bytes remain.\n");
    return 0;
}

/* Length-bounded validation accepts full-buffer reads safely, rejecting extras. */
static int drain(int fd, const char *expected) {
    size_t used = 4;
    for (;;) {
        unsigned char buf[128];
        ssize_t n = read(fd, buf, sizeof(buf));
        if (n > 0) {
            if ((size_t)n > 10-used || memcmp(buf, expected+used, (size_t)n) != 0) {
                fprintf(stderr, "Drain payload mismatch/extra bytes\n"); return -1;
            }
            used += (size_t)n;
        } else if (n == -1 && errno == EINTR) {
            continue;
        } else if (n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (used != 10) { fprintf(stderr, "Drain ended before expected bytes\n"); return -1; }
            printf("Verified ten bytes; drain reached EAGAIN.\n");
            return 0;
        } else {
            if (n == -1) perror("read(drain)");
            else fprintf(stderr, "Unexpected EOF with owned writer still open\n");
            return -1;
        }
    }
}

int main(void) {
    int pipes[2] = {-1, -1}, epfd = -1, registered = 0, result = EXIT_FAILURE;
    if (pipe(pipes) == -1) { perror("pipe"); goto cleanup; }
    int flags = fcntl(pipes[0], F_GETFL);
    if (flags == -1 || fcntl(pipes[0], F_SETFL, flags|O_NONBLOCK) == -1) {
        perror("fcntl"); goto cleanup;
    }
    epfd = epoll_create1(EPOLL_CLOEXEC);
    if (epfd == -1) { perror("epoll_create1"); goto cleanup; }
    struct epoll_event event = {0};
    event.events = EPOLLIN;
    event.data.fd = pipes[0];
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, pipes[0], &event) == -1) {
        perror("epoll_ctl(ADD)"); goto cleanup;
    }
    registered = 1;
    printf("LT: nonblocking descriptor, level-triggered notification.\n");
    if (write_all(pipes[1], "0123456789", 10) == -1 ||
        wait_event(epfd, pipes[0], 1000) != 1 || first_four(pipes[0], "0123456789") == -1) goto cleanup;
    if (wait_event(epfd, pipes[0], 1000) != 1) {
        fprintf(stderr, "Expected repeated LT readiness\n"); goto cleanup;
    }
    printf("LT repeated readiness observed for unread bytes.\n");
    if (drain(pipes[0], "0123456789") == -1) goto cleanup;

    event.events = EPOLLIN|EPOLLET;
    if (epoll_ctl(epfd, EPOLL_CTL_MOD, pipes[0], &event) == -1) {
        perror("epoll_ctl(MOD)"); goto cleanup;
    }
    printf("ET: old unread data alone does not guarantee another notification.\n");
    if (write_all(pipes[1], "ABCDEFGHIJ", 10) == -1 ||
        wait_event(epfd, pipes[0], 1000) != 1 || first_four(pipes[0], "ABCDEFGHIJ") == -1) goto cleanup;
    int repeat = wait_event(epfd, pipes[0], 200);
    if (repeat == -1) goto cleanup;
    if (repeat == 0) printf("ET probe timed out while six bytes remained unread.\n");
    else printf("ET repeat observed; do not rely on repeated notifications.\n");
    /* Additional writes may notify even when old bytes remain. Drain, or retain
     * application-ready state; do not infer a universal empty-to-nonempty rule. */
    if (drain(pipes[0], "ABCDEFGHIJ") == -1) goto cleanup;
    result = EXIT_SUCCESS;
cleanup:
    if (registered && epoll_ctl(epfd, EPOLL_CTL_DEL, pipes[0], NULL) == -1) {
        perror("epoll_ctl(DEL)"); result = EXIT_FAILURE;
    }
    if (close_owned(&pipes[0]) == -1) result = EXIT_FAILURE;
    if (close_owned(&pipes[1]) == -1) result = EXIT_FAILURE;
    if (close_owned(&epfd) == -1) result = EXIT_FAILURE;
    if (result == EXIT_SUCCESS) printf("epoll demo completed successfully.\n");
    return result;
}
