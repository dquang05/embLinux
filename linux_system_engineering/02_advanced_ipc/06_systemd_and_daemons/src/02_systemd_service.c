/** Foreground service: systemd integration needs no libsystemd dependency. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

/* Signal-safe notification; all I/O remains in main. */
static volatile sig_atomic_t running = 1;

static void stop(int sig)
{
    (void)sig;
    running = 0;
}

int main(void)
{
    struct sigaction sa = {0};
    sigset_t managed;
    sa.sa_handler = stop;
    if (sigemptyset(&sa.sa_mask) == -1 ||
        sigaction(SIGTERM, &sa, NULL) == -1 ||
        sigaction(SIGINT, &sa, NULL) == -1 ||
        sigemptyset(&managed) == -1 ||
        sigaddset(&managed, SIGTERM) == -1 ||
        sigaddset(&managed, SIGINT) == -1 ||
        sigprocmask(SIG_UNBLOCK, &managed, NULL) == -1) {
        perror("signal setup");
        return EXIT_FAILURE;
    }
    /* Let broken stdout pipes reach the ordinary output-error path. */
    sa.sa_handler = SIG_IGN;
    if (sigaction(SIGPIPE, &sa, NULL) == -1) {
        perror("SIGPIPE setup");
        return EXIT_FAILURE;
    }
    /* Set before output, including redirected-output tests. */
    if (setvbuf(stdout, NULL, _IOLBF, 0) != 0) {
        fputs("stdout buffering setup failed\n", stderr);
        return EXIT_FAILURE;
    }
    if (printf("Service started: pid=%ld\n", (long)getpid()) < 0 ||
        fflush(stdout) == EOF || ferror(stdout))
        goto output_error;
    while (running) {
        if (puts("Service heartbeat") == EOF ||
            fflush(stdout) == EOF || ferror(stdout))
            goto output_error;
        struct timespec delay = {.tv_sec = 1, .tv_nsec = 0};
        /* A signal between the flag check and sleep can delay shutdown by
         * one interval. Other interruptions resume the remaining delay. */
        while (running && nanosleep(&delay, &delay) == -1) {
            if (errno != EINTR) {
                perror("nanosleep");
                return EXIT_FAILURE;
            }
        }
    }
    if (puts("Service shutting down") == EOF ||
        fflush(stdout) == EOF || ferror(stdout))
        goto output_error;
    return EXIT_SUCCESS;

output_error:
    fputs("stdout write/flush failed\n", stderr);
    return EXIT_FAILURE;
}
