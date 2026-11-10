#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

struct signal_event {
    int signo;
    int code;
    pid_t sender;
    uid_t uid;
};
/* POSIX pipes support at least this atomic-write size. */
_Static_assert(sizeof(struct signal_event) <= _POSIX_PIPE_BUF,
               "event must fit in one atomic pipe write");
static volatile sig_atomic_t event_fd = -1;
static volatile sig_atomic_t notification_lost = 0;
static volatile sig_atomic_t running = 1;

static void siginfo_handler(int sig, siginfo_t *info, void *context)
{
    int saved_errno = errno;
    (void)context;
    struct signal_event event = {0};
    event.signo = sig;
    event.code = info->si_code;
    /* These fields are meaningful for the senders this example recognizes. */
    if (info->si_code == SI_USER || info->si_code == SI_QUEUE) {
        event.sender = info->si_pid;
        event.uid = info->si_uid;
    }
    /* Nonblocking, <= PIPE_BUF: queue the whole record or report loss.
     * Do not retry EINTR/EAGAIN or call formatted I/O inside this handler. */
    if (write((int)event_fd, &event, sizeof(event)) != (ssize_t)sizeof(event))
        notification_lost = 1;
    errno = saved_errno;
}

static void stop(int sig)
{
    (void)sig;
    running = 0;
}

int main(void)
{
    sigset_t managed;
    if (sigemptyset(&managed) == -1 ||
        sigaddset(&managed, SIGUSR1) == -1 ||
        sigaddset(&managed, SIGUSR2) == -1 ||
        sigaddset(&managed, SIGINT) == -1 ||
        sigaddset(&managed, SIGTERM) == -1 ||
        sigprocmask(SIG_BLOCK, &managed, NULL) == -1) {
        perror("block managed signals during setup");
        return EXIT_FAILURE;
    }
    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }
    int result = EXIT_FAILURE;
    /* Keep self-pipe records distinct from stdio if the launcher closed a
     * standard descriptor. This example requires all three to be open. */
    if (pipefd[0] <= STDERR_FILENO || pipefd[1] <= STDERR_FILENO) {
        fputs("Open stdin/stdout/stderr before running this example.\n", stderr);
        goto cleanup;
    }
    /* Store the handler-visible descriptor only if sig_atomic_t can hold it. */
    if ((uintmax_t)pipefd[1] > (uintmax_t)SIG_ATOMIC_MAX) {
        fputs("pipe descriptor does not fit sig_atomic_t\n", stderr);
        goto cleanup;
    }
    for (int i = 0; i < 2; ++i) {
        int flags = fcntl(pipefd[i], F_GETFL);
        if (flags == -1 || fcntl(pipefd[i], F_SETFL, flags | O_NONBLOCK) == -1 ||
            fcntl(pipefd[i], F_SETFD, FD_CLOEXEC) == -1) {
            perror("pipe flags");
            goto cleanup;
        }
    }
    event_fd = (sig_atomic_t)pipefd[1];
    struct sigaction sa = {0};
    sa.sa_mask = managed; /* Serialize these handlers with each other. */
    sa.sa_sigaction = siginfo_handler;
    sa.sa_flags = SA_SIGINFO;
    if (sigaction(SIGUSR1, &sa, NULL) == -1 ||
        sigaction(SIGUSR2, &sa, NULL) == -1) {
        perror("SA_SIGINFO setup");
        goto cleanup;
    }
    sa.sa_handler = stop;
    sa.sa_flags = 0;
    if (sigaction(SIGINT, &sa, NULL) == -1 ||
        sigaction(SIGTERM, &sa, NULL) == -1 ||
        sigprocmask(SIG_UNBLOCK, &managed, NULL) == -1) {
        perror("stop setup/unblock");
        goto cleanup;
    }
    if (setvbuf(stdout, NULL, _IOLBF, 0) != 0)
        goto cleanup;
    printf("My PID is %jd\n", (intmax_t)getpid());
    puts("SA_SIGINFO ready: send SIGUSR1/SIGUSR2; SIGINT/SIGTERM stops.");
    struct signal_event event;
    size_t used = 0;
    int warned = 0;
    result = EXIT_SUCCESS;
    while (running) {
        if (notification_lost && !warned) {
            fputs("Self-pipe notification lost (full pipe or write error).\n", stderr);
            warned = 1;
        }
        struct pollfd pfd = {.fd = pipefd[0], .events = POLLIN};
        int rc = poll(&pfd, 1, 1000);
        if (rc == -1 && errno == EINTR)
            continue;
        if (rc == 0)
            continue;
        if (rc == -1 || !(pfd.revents & POLLIN)) {
            fputs("self-pipe poll failed\n", stderr);
            result = EXIT_FAILURE;
            break;
        }
        ssize_t n = read(pipefd[0], (unsigned char *)&event + used,
                         sizeof(event) - used);
        if (n == -1 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (n <= 0) {
            fputs("self-pipe read failed\n", stderr);
            result = EXIT_FAILURE;
            break;
        }
        used += (size_t)n;
        if (used != sizeof(event))
            continue;
        used = 0;
        /* All string conversion/formatting occurs in ordinary main flow. */
        printf("[MAIN] Received signal %d (%s), si_code=%d\n",
               event.signo, strsignal(event.signo), event.code);
        if (event.code == SI_USER || event.code == SI_QUEUE)
            printf("Sender PID: %jd; UID: %ju\n",
                   (intmax_t)event.sender, (uintmax_t)event.uid);
    }
    puts("SA_SIGINFO shutting down.");
    if (fflush(stdout) == EOF || ferror(stdout))
        result = EXIT_FAILURE;

cleanup:
    /* No handler may write after descriptors close. Leave managed signals
     * blocked until this standalone process exits; queued events may remain. */
    if (sigprocmask(SIG_BLOCK, &managed, NULL) == -1) {
        perror("block signals for cleanup");
        return EXIT_FAILURE;
    }
    if (notification_lost && result == EXIT_SUCCESS)
        fputs("Some self-pipe notifications were lost.\n", stderr);
    if (close(pipefd[0]) == -1)
        result = EXIT_FAILURE;
    if (close(pipefd[1]) == -1)
        result = EXIT_FAILURE;
    return result;
}
