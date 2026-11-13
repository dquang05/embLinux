/* One bounded, NUL-terminated message through an ordinary pipe. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <string.h>

/* Parent owns this exact child. Return -1 only if reaping could not be confirmed.
 * A five-second watchdog also handles a stopped or non-progressing child.
 * This is a teaching-example limit, not a real-time scheduling guarantee. */
static int finish_child(pid_t pid, int abort_child) {
    struct timespec start, now, pause = {0, 10000000};
    int status;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1)
        abort_child = 1;
    else
        start.tv_sec += 5;
    while (!abort_child) {
        pid_t got = waitpid(pid, &status, WNOHANG);
        if (got == pid)
            goto joined;
        if (got == -1 && errno != EINTR) {
            /* No child remains waitable on ECHILD: never signal a reusable PID. */
            perror("waitpid");
            return -1;
        }
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1 ||
            (now.tv_sec > start.tv_sec ||
             (now.tv_sec == start.tv_sec && now.tv_nsec >= start.tv_nsec))) {
            fprintf(stderr, "Child completion deadline exceeded\n");
            abort_child = 1;
            break;
        }
        (void)nanosleep(&pause, NULL);
    }
    /* Never signal a process group or a PID obtained from a global search. */
    if (kill(pid, SIGKILL) == -1 && errno != ESRCH)
        perror("kill owned child");
    pid_t got;
    do { got = waitpid(pid, &status, 0); } while (got == -1 && errno == EINTR);
    if (got != pid) {
        perror("waitpid after cancellation");
        return -1;
    }
joined:
    if (WIFSIGNALED(status)) {
        fprintf(stderr, "Child terminated by signal %d\n", WTERMSIG(status));
        return 1;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        fprintf(stderr, "Child did not exit successfully\n");
        return 1;
    }
    return abort_child ? 1 : 0;
}

static int ignore_sigpipe(void) {
    struct sigaction action = {0};
    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);
    return sigaction(SIGPIPE, &action, NULL);
}


int main(void) {
    /* Restore wait ownership if the invoking environment ignored SIGCHLD. */
    struct sigaction child_action = {0};
    child_action.sa_handler = SIG_DFL;
    sigemptyset(&child_action.sa_mask);
    if (sigaction(SIGCHLD, &child_action, NULL) == -1) {
        perror("SIGCHLD disposition"); return EXIT_FAILURE;
    }
    const char message[] = "Hello from Parent Process!";
    int pfd[2], failed = 0;
    if (ignore_sigpipe() == -1 || pipe(pfd) == -1) {
        perror("pipe setup"); return EXIT_FAILURE;
    }
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork"); close(pfd[0]); close(pfd[1]); return EXIT_FAILURE;
    }
    if (pid == 0) {
        char buffer[256];
        size_t used = 0;
        close(pfd[1]);
        for (;;) {
            ssize_t n = read(pfd[0], buffer + used, sizeof(buffer) - used);
            if (n == -1 && errno == EINTR) continue;
            if (n < 0) { perror("read pipe"); failed = 1; break; }
            if (n == 0) break;
            used += (size_t)n;
            if (used == sizeof(buffer)) { failed = 1; break; }
        }
        if (!failed && (used != sizeof(message) || buffer[used - 1] != '\0' ||
                        memcmp(buffer, message, sizeof(message)) != 0)) {
            fprintf(stderr, "Incomplete or invalid pipe message\n"); failed = 1;
        }
        if (!failed) printf("[Child] Message received: %s\n", buffer);
        if (close(pfd[0]) == -1) { perror("close pipe reader"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    close(pfd[0]);
    size_t sent = 0;
    while (sent < sizeof(message)) {
        ssize_t n = write(pfd[1], message + sent, sizeof(message) - sent);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { perror("write pipe"); failed = 1; break; }
        sent += (size_t)n;
    }
    if (close(pfd[1]) == -1) { perror("close pipe writer"); failed = 1; }
    if (finish_child(pid, failed) != 0) failed = 1;
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
