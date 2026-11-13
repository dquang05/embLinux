/* Observe a blocking pipe read and libc output; no external file/network target. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int close_owned(int *fd) {
    if (*fd == -1) return 0;
    int old = *fd;
    *fd = -1; /* Linux: do not retry close after an error. */
    if (close(old) == -1) { perror("close"); return -1; }
    return 0;
}

static int reap(pid_t *child, int cancel) {
    if (*child <= 0) return 0;
    int failed = 0, status;
    if (cancel && kill(*child, SIGKILL) == -1 && errno != ESRCH) { perror("kill owned child"); failed = 1; }
    pid_t got;
    do { got = waitpid(*child, &status, 0); } while (got == -1 && errno == EINTR);
    if (got == -1) { perror("waitpid"); return -1; }
    *child = -1;
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) { fputs("Child failed\n", stderr); failed = 1; }
    return failed ? -1 : 0;
}

int main(void) {
    int p[2] = {-1, -1}, result = 1;
    pid_t child = -1;
    const unsigned char expected[] = "trace payload\n";
    struct sigaction action = {0};
    if (sigemptyset(&action.sa_mask) == -1) { perror("sigemptyset"); goto done; }
    action.sa_handler = SIG_DFL;
    if (sigaction(SIGCHLD, &action, NULL) == -1) { perror("SIGCHLD"); goto done; }
    action.sa_handler = SIG_IGN;
    if (sigaction(SIGPIPE, &action, NULL) == -1) { perror("SIGPIPE"); goto done; }
    if (pipe(p) == -1) { perror("pipe"); goto done; }
    child = fork();
    if (child == -1) { perror("fork"); goto done; }
    if (child == 0) {
        if (close_owned(&p[0]) == -1) _exit(1);
        struct timespec delay = {0, 60000000L};
        while (nanosleep(&delay, &delay) == -1) if (errno != EINTR) _exit(1);
        size_t sent = 0;
        while (sent < sizeof(expected)-1) {
            ssize_t n = write(p[1], expected+sent, sizeof(expected)-1-sent);
            if (n == -1 && errno == EINTR) continue;
            if (n <= 0) _exit(1);
            sent += (size_t)n;
        }
        _exit(close_owned(&p[1]) == -1 ? 1 : 0);
    }
    if (close_owned(&p[1]) == -1) goto done;
    size_t used = 0;
    for (;;) {
        unsigned char buffer[32];
        ssize_t n = read(p[0], buffer, sizeof(buffer));
        if (n == -1 && errno == EINTR) continue;
        if (n == -1) { perror("read"); goto done; }
        if (n == 0) break;
        if ((size_t)n > sizeof(expected)-1-used || memcmp(buffer, expected+used, (size_t)n) != 0) {
            fputs("Unexpected pipe bytes\n", stderr); goto done;
        }
        used += (size_t)n;
    }
    if (used != sizeof(expected)-1) { fputs("Premature EOF\n", stderr); goto done; }
    if (reap(&child, 0) == -1) goto done;
    result = 0;
done:
    if (close_owned(&p[0]) == -1) result = 1;
    if (close_owned(&p[1]) == -1) result = 1;
    if (reap(&child, 1) == -1) result = 1;
    if (result == 0 && (puts("Trace lab: verified 14 pipe bytes and EOF.") == EOF || fflush(stdout) == EOF)) result = 1;
    return result;
}
