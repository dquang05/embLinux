#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void sigint_handler(int sig)
{
    int saved_errno = errno;
    (void)sig;
    /* Async-signal-safe, best-effort output: no stdio and no retry loop.
     * A slow stdout can still block; this is not a production logging path. */
    const char msg[] = "\n[HANDLER] Received SIGINT! Repeated blocked instances coalesce.\n";
    (void)write(STDOUT_FILENO, msg, sizeof(msg) - 1);
    errno = saved_errno;
}

static int print_pending_signals(void)
{
    sigset_t pending;
    if (sigpending(&pending) == -1)
        return -1;
    int member = sigismember(&pending, SIGINT);
    if (member == -1)
        return -1;
    puts(member ? "[MAIN] SIGINT is PENDING." : "[MAIN] No SIGINT pending.");
    return 0;
}

int main(void)
{
    struct sigaction sa = {0};
    sigset_t block_set, launch_mask, phase_mask;
    if (sigemptyset(&block_set) == -1 ||
        sigaddset(&block_set, SIGINT) == -1 ||
        sigprocmask(SIG_BLOCK, &block_set, &launch_mask) == -1) {
        perror("save launch mask and block SIGINT");
        return EXIT_FAILURE;
    }
    sa.sa_handler = sigint_handler;
    if (sigemptyset(&sa.sa_mask) == -1 ||
        sigaction(SIGINT, &sa, NULL) == -1 ||
        sigprocmask(SIG_UNBLOCK, &block_set, NULL) == -1) {
        perror("establish initial unblocked SIGINT");
        return EXIT_FAILURE;
    }
    if (setvbuf(stdout, NULL, _IOLBF, 0) != 0)
        return EXIT_FAILURE;
    printf("My PID is %jd\n", (intmax_t)getpid());
    puts("1. Demonstration starts with SIGINT explicitly UNBLOCKED.");
    sleep(3);

    if (sigprocmask(SIG_BLOCK, &block_set, &phase_mask) == -1) {
        perror("block SIGINT");
        return EXIT_FAILURE;
    }
    puts("2. SIGINT is now BLOCKED. Send several instances during this phase.");
    for (int i = 5; i > 0; --i) {
        printf("Sleeping %d...\n", i);
        sleep(1);
        if (print_pending_signals() == -1) {
            perror("inspect pending set");
            return EXIT_FAILURE;
        }
    }
    /* phase_mask is known to have SIGINT unblocked; an arbitrary saved mask
     * would not establish this. Queued standard instances merge while blocked. */
    puts("3. Restoring the known-unblocked demonstration mask.");
    if (fflush(stdout) == EOF ||
        sigprocmask(SIG_SETMASK, &phase_mask, NULL) == -1) {
        perror("restore demonstration mask/flush");
        return EXIT_FAILURE;
    }
    int initially_blocked = sigismember(&launch_mask, SIGINT);
    if (initially_blocked == -1 ||
        sigprocmask(SIG_SETMASK, &launch_mask, NULL) == -1) {
        perror("restore launch mask");
        return EXIT_FAILURE;
    }
    printf("Launch mask restored (SIGINT originally %s).\n",
           initially_blocked ? "blocked" : "unblocked");
    return fflush(stdout) == EOF || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
}
