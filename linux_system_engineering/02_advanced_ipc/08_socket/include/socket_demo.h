#ifndef SOCKET_DEMO_H
#define SOCKET_DEMO_H
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define DEMO_CAPACITY 256
#define DEMO_TCP_TEXT "hello over TCP\n"

/* Standalone-example policy: a broken stream reports EPIPE instead of SIGPIPE. */
static inline int demo_ignore_sigpipe(void)
{
    struct sigaction action = {0};
    action.sa_handler = SIG_IGN;
    if (sigemptyset(&action.sa_mask) == -1)
        return -1;
    return sigaction(SIGPIPE, &action, NULL);
}

/* Linux socket I/O timeouts also cover accept/connect. These are per-operation
 * waits, not a total transaction deadline or a hard real-time guarantee. */
static inline int demo_timeouts(int fd)
{
    struct timeval timeout = {.tv_sec = 5, .tv_usec = 0};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1)
        return -1;
    return setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
}

static inline int demo_send_all(int fd, const void *data, size_t size)
{
    const unsigned char *bytes = data;
    size_t sent = 0;
    while (sent < size) {
        ssize_t n = send(fd, bytes + sent, size - sent, 0);
        if (n == -1 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (n == 0)
                errno = EIO;
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

/* EOF delimits this one-message protocol. recv may return only part of it.
 * At capacity, read one extra byte to distinguish exact-fit EOF from oversize. */
static inline int demo_receive_to_eof(int fd, void *data, size_t capacity,
                                      size_t *size)
{
    unsigned char *bytes = data;
    size_t used = 0;
    for (;;) {
        unsigned char extra;
        void *destination = used < capacity ? bytes + used : &extra;
        size_t available = used < capacity ? capacity - used : 1;
        ssize_t n = recv(fd, destination, available, 0);
        if (n == -1 && errno == EINTR)
            continue;
        if (n == -1)
            return -1;
        if (n == 0) {
            *size = used;
            return 0;
        }
        if (used == capacity) {
            errno = EMSGSIZE;
            return -1;
        }
        used += (size_t)n;
    }
}

static inline int demo_close(int fd, int result)
{
    /* Linux close must not be retried after EINTR: the FD may be released. */
    if (fd >= 0 && close(fd) == -1) {
        perror("close");
        return EXIT_FAILURE;
    }
    return result;
}
#endif
