#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/signalfd.h> /* Linux-specific; not a POSIX interface. */
#include <unistd.h>

int main(void)
{
    sigset_t mask;
    if (sigemptyset(&mask) == -1 || sigaddset(&mask, SIGINT) == -1 ||
        sigaddset(&mask, SIGQUIT) == -1 ||
        sigprocmask(SIG_BLOCK, &mask, NULL) == -1) {
        perror("signal set/block");
        return EXIT_FAILURE;
    }
    int sfd = signalfd(-1, &mask, SFD_CLOEXEC);
    if (sfd == -1) {
        perror("signalfd");
        return EXIT_FAILURE;
    }
    int result = EXIT_SUCCESS;
    if (setvbuf(stdout, NULL, _IOLBF, 0) != 0) {
        result = EXIT_FAILURE;
        goto cleanup;
    }
    printf("My PID is %jd\n", (intmax_t)getpid());
    puts("Synchronous Linux signalfd: send SIGINT for an event, SIGQUIT to exit.");
    for (;;) {
        struct signalfd_siginfo info;
        ssize_t n = read(sfd, &info, sizeof(info));
        if (n == -1 && errno == EINTR)
            continue;
        if (n == -1) {
            perror("read signalfd");
            result = EXIT_FAILURE;
            break;
        }
        if (n != (ssize_t)sizeof(info)) {
            fputs("Unexpected signalfd record length\n", stderr);
            result = EXIT_FAILURE;
            break;
        }
        if (info.ssi_signo == SIGINT)
            puts("[SYNC] Read SIGINT from signalfd; no asynchronous handler.");
        else if (info.ssi_signo == SIGQUIT) {
            puts("[SYNC] Read SIGQUIT from signalfd. Exiting cleanly.");
            break;
        }
    }
    if (fflush(stdout) == EOF || ferror(stdout))
        result = EXIT_FAILURE;
cleanup:
    /* Selected signals remain blocked until this standalone program exits. */
    if (close(sfd) == -1) {
        perror("close signalfd");
        result = EXIT_FAILURE;
    }
    return result;
}
