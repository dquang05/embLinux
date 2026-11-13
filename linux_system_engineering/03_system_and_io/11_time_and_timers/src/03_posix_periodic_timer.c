/** POSIX monotonic periodic timer with synchronous signal acceptance.
 * Single-threaded standalone demo; no external sender uses TIMER_SIGNAL.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TIMER_SIGNAL (SIGRTMIN + 1)
#define TARGET_TICKS 5
#define TIMER_COOKIE 0xBEEF

int main(void) {
    int result = EXIT_FAILURE, created = 0, action_set = 0, restore_safe = 1;
    timer_t timer;
    sigset_t set, old_mask, pending;
    struct sigaction action = {0}, old_action;
    if (TIMER_SIGNAL > SIGRTMAX || sigemptyset(&set) == -1 ||
        sigaddset(&set, TIMER_SIGNAL) == -1 ||
        sigprocmask(SIG_BLOCK, &set, &old_mask) == -1) {
        fprintf(stderr, "Cannot establish timer signal mask\n");
        return EXIT_FAILURE;
    }
    if (sigpending(&pending) == -1) {
        perror("sigpending");
        goto cleanup;
    }
    if (sigismember(&pending, TIMER_SIGNAL) != 0) {
        fprintf(stderr, "Timer signal already pending; refusing to consume it\n");
        goto cleanup;
    }
    /* Normalize an inherited SIG_IGN while keeping delivery blocked. */
    action.sa_handler = SIG_DFL;
    if (sigemptyset(&action.sa_mask) == -1 ||
        sigaction(TIMER_SIGNAL, &action, &old_action) == -1) {
        perror("sigaction(timer)");
        goto cleanup;
    }
    action_set = 1;
    struct sigevent sev = {0};
    sev.sigev_notify = SIGEV_SIGNAL;
    sev.sigev_signo = TIMER_SIGNAL;
    sev.sigev_value.sival_int = TIMER_COOKIE;
    if (timer_create(CLOCK_MONOTONIC, &sev, &timer) == -1) {
        perror("timer_create");
        goto cleanup;
    }
    created = 1;
    struct timespec deadline;
    if (clock_gettime(CLOCK_MONOTONIC, &deadline) == -1) {
        perror("clock_gettime");
        goto cleanup;
    }
    deadline.tv_sec += 5; /* Demo budget, not a hard realtime guarantee. */
    struct itimerspec its = {{0, 150000000L}, {0, 300000000L}};
    if (timer_settime(timer, 0, &its, NULL) == -1) {
        perror("timer_settime(arm)");
        goto cleanup;
    }
    printf("Demo 03: POSIX timer, first 300ms, period 150ms\n");
    for (int ticks = 0; ticks < TARGET_TICKS;) {
        struct timespec now, remaining;
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
            perror("clock_gettime");
            goto cleanup;
        }
        remaining.tv_sec = deadline.tv_sec - now.tv_sec;
        remaining.tv_nsec = deadline.tv_nsec - now.tv_nsec;
        if (remaining.tv_nsec < 0) {
            remaining.tv_sec--;
            remaining.tv_nsec += 1000000000L;
        }
        if (remaining.tv_sec < 0 ||
            (remaining.tv_sec == 0 && remaining.tv_nsec == 0)) {
            fprintf(stderr, "Timer notification budget expired\n");
            goto cleanup;
        }
        /* sigtimedwait takes a relative timeout, independently of the timer's
         * CLOCK_MONOTONIC clock. Recheck the budget after unrelated EINTR. */
        if (remaining.tv_sec >= 2) remaining = (struct timespec){2, 0};
        siginfo_t info;
        int s = sigtimedwait(&set, &info, &remaining);
        if (s == -1) {
            if (errno == EINTR) continue;
            perror("sigtimedwait(notification)");
            goto cleanup;
        }
        if (s != TIMER_SIGNAL || info.si_code != SI_TIMER ||
            info.si_value.sival_int != TIMER_COOKIE) {
            fprintf(stderr, "Unexpected timer notification\n");
            goto cleanup;
        }
        int overruns = timer_getoverrun(timer);
        if (overruns == -1) {
            perror("timer_getoverrun");
            goto cleanup;
        }
        ++ticks; /* Notifications, not all expirations: overruns are separate. */
        printf("[TICK #%d] Payload: 0x%X | Overruns: %d\n",
               ticks, info.si_value.sival_int, overruns);
    }
    result = EXIT_SUCCESS;

cleanup:
    if (created) {
        const struct itimerspec off = {{0, 0}, {0, 0}};
        if (timer_settime(timer, 0, &off, NULL) == -1) {
            perror("timer_settime(disarm)");
            result = EXIT_FAILURE;
        }
        if (timer_delete(timer) == -1) {
            perror("timer_delete");
            result = EXIT_FAILURE;
            restore_safe = 0; /* Timer may still generate this signal. */
        } else {
            /* Deletion does not promise pending signals disappear. With no
             * outside sender, at most one owned timer notification remains. */
            const struct timespec zero = {0, 0};
            int s = sigtimedwait(&set, NULL, &zero);
            if (s != TIMER_SIGNAL && !(s == -1 && errno == EAGAIN)) {
                perror("sigtimedwait(cleanup)");
                result = EXIT_FAILURE;
                restore_safe = 0;
            }
        }
    }
    if (action_set && sigaction(TIMER_SIGNAL, &old_action, NULL) == -1) {
        perror("restore timer disposition");
        result = EXIT_FAILURE;
    }
    if (restore_safe) {
        if (sigprocmask(SIG_SETMASK, &old_mask, NULL) == -1) {
            perror("restore signal mask");
            result = EXIT_FAILURE;
        }
    } else {
        fprintf(stderr, "Cleanup uncertain; timer signal stays blocked until exit\n");
    }
    if (result == EXIT_SUCCESS) printf("POSIX timer deleted. Demo 03 completed successfully.\n");
    return result;
}
