/** Linux timerfd expiration counts consumed in a small level-triggered epoll loop. */
#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <time.h>
#include <unistd.h>

#define TOTAL_TICKS UINT64_C(5)

int main(void) {
    int result = EXIT_FAILURE, tfd = -1, epfd = -1;
    uint64_t total = 0;
    struct timespec start;
    tfd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (tfd == -1) {
        perror("timerfd_create");
        goto cleanup;
    }
    const struct itimerspec its = {{0, 200000000L}, {0, 200000000L}};
    if (timerfd_settime(tfd, 0, &its, NULL) == -1) {
        perror("timerfd_settime");
        goto cleanup;
    }
    epfd = epoll_create1(EPOLL_CLOEXEC);
    if (epfd == -1) {
        perror("epoll_create1");
        goto cleanup;
    }
    struct epoll_event event = {0};
    event.events = EPOLLIN;
    event.data.fd = tfd;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, tfd, &event) == -1) {
        perror("epoll_ctl");
        goto cleanup;
    }
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
        perror("clock_gettime(start)");
        goto cleanup;
    }
    printf("Demo 04: timerfd in epoll, target = %" PRIu64 " expirations\n", TOTAL_TICKS);
    while (total < TOTAL_TICKS) {
        struct timespec now;
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
            perror("clock_gettime(budget)");
            goto cleanup;
        }
        double elapsed = (double)(now.tv_sec - start.tv_sec) +
                         (double)(now.tv_nsec - start.tv_nsec) / 1e9;
        if (elapsed >= 5.0) {
            fprintf(stderr, "Timerfd demonstration budget expired\n");
            goto cleanup;
        }
        int n = epoll_wait(epfd, &event, 1, 1000);
        if (n == -1) {
            if (errno == EINTR) continue;
            perror("epoll_wait");
            goto cleanup;
        }
        if (n == 0) continue;
        if (event.data.fd != tfd || !(event.events & EPOLLIN) ||
            (event.events & (EPOLLERR | EPOLLHUP))) {
            fprintf(stderr, "Unexpected epoll timer event\n");
            goto cleanup;
        }
        uint64_t expirations;
        ssize_t size = read(tfd, &expirations, sizeof(expirations));
        if (size == -1) {
            if (errno == EINTR || errno == EAGAIN) continue;
            perror("read(timerfd)");
            goto cleanup;
        }
        if (size != (ssize_t)sizeof(expirations) || expirations == 0) {
            fprintf(stderr, "Unexpected timerfd read size/count\n");
            goto cleanup;
        }
        if (expirations > UINT64_MAX - total) {
            fprintf(stderr, "Expiration counter overflow\n");
            goto cleanup;
        }
        total += expirations;
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
            perror("clock_gettime(event)");
            goto cleanup;
        }
        elapsed = (double)(now.tv_sec - start.tv_sec) +
                  (double)(now.tv_nsec - start.tv_nsec) / 1e9;
        printf("Elapsed: %.3fs | Expirations: %" PRIu64 " | Total: %" PRIu64 "\n",
               elapsed, expirations, total);
    }
    result = EXIT_SUCCESS;

cleanup:
    /* Closing the last timerfd reference releases its timer; no dup/fork here. */
    if (tfd != -1 && close(tfd) == -1) {
        perror("close(timerfd)");
        result = EXIT_FAILURE;
    }
    if (epfd != -1 && close(epfd) == -1) {
        perror("close(epoll)");
        result = EXIT_FAILURE;
    }
    if (result == EXIT_SUCCESS) {
        printf("Processed %" PRIu64 " expirations; descriptors closed successfully.\n", total);
    }
    return result;
}
