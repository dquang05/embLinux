#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* The only state shared with the asynchronous handler. */
static volatile sig_atomic_t keep_running = 1;

static void handle_signal(int sig)
{
    (void)sig;
    keep_running = 0;
}

int main(void)
{
    struct sigaction sa = {0};
    sigset_t stop_set;
    sa.sa_handler = handle_signal;
    if (sigemptyset(&sa.sa_mask) == -1 ||
        sigaction(SIGINT, &sa, NULL) == -1 ||
        sigaction(SIGTERM, &sa, NULL) == -1) {
        perror("stop handler setup");
        return EXIT_FAILURE;
    }
    sa.sa_handler = SIG_IGN;
    if (sigaction(SIGQUIT, &sa, NULL) == -1 ||
        sigemptyset(&stop_set) == -1 ||
        sigaddset(&stop_set, SIGINT) == -1 ||
        sigaddset(&stop_set, SIGTERM) == -1 ||
        sigprocmask(SIG_UNBLOCK, &stop_set, NULL) == -1) {
        perror("signal policy setup");
        return EXIT_FAILURE;
    }
    /* Standalone program policy: our stop signals must be deliverable even
     * when the launcher blocked them. Unrelated masks are unchanged. */
    if (setvbuf(stdout, NULL, _IOLBF, 0) != 0)
        return EXIT_FAILURE;
    printf("My PID is %jd\n", (intmax_t)getpid());
    puts("Send SIGINT or SIGTERM for cooperative shutdown; SIGQUIT is ignored.");
    puts("SIGKILL cannot be caught and bypasses cleanup.");

    while (keep_running) {
        puts("Working...");
        /* A stop between the flag check and sleep can delay exit one second
         * under ordinary scheduling; this is not an atomic-wait design. */
        sleep(1);
    }
    puts("Received termination signal. Cleaning up resources...");
    puts("Done. Exiting safely.");
    return fflush(stdout) == EOF || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
