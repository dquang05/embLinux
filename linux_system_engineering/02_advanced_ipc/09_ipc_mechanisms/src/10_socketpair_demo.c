/* Bounded NUL-delimited request/reply on each retained full-duplex socket. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <poll.h>
#include <string.h>
#include <sys/socket.h>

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


/* Each frame gets one monotonic deadline. Nonblocking descriptors keep poll's
 * readiness from turning into an unbounded read/write under a changed peer. */
static int transfer_frame(int fd, char *frame, size_t size, int sending) {
    struct timespec start, now;
    size_t used = 0;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) return -1;
    while (used < size) {
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) return -1;
        long elapsed = (now.tv_sec - start.tv_sec) * 1000 +
                       (now.tv_nsec - start.tv_nsec) / 1000000;
        if (elapsed >= 3000) { errno = ETIMEDOUT; return -1; }
        struct pollfd event = {.fd = fd, .events = sending ? POLLOUT : POLLIN};
        int rc = poll(&event, 1, (int)(3000 - elapsed));
        if (rc == -1 && errno == EINTR) continue;
        if (rc < 0) return -1;
        if (rc == 0) { errno = ETIMEDOUT; return -1; }
        if (event.revents & POLLNVAL) { errno = EBADF; return -1; }
        ssize_t n = sending ? write(fd, frame + used, size - used) :
                              read(fd, frame + used, 1);
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (n < 0) return -1;
        if (n == 0) { errno = EPROTO; return -1; }
        used += (size_t)n;
        if (!sending && frame[used - 1] == '\0') return 0;
    }
    if (sending) return 0;
    errno = EMSGSIZE; return -1;
}

int main(void) {
    /* Restore wait ownership if the invoking environment ignored SIGCHLD. */
    struct sigaction child_action = {0};
    child_action.sa_handler = SIG_DFL;
    sigemptyset(&child_action.sa_mask);
    if (sigaction(SIGCHLD, &child_action, NULL) == -1) {
        perror("SIGCHLD disposition"); return EXIT_FAILURE;
    }
    int pair[2], failed = 0;
    char command[] = "EXECUTE_CALIBRATION_ROUTINE";
    char reply[] = "STATUS_OK: Task executed successfully by Child PID.";
    if (ignore_sigpipe() == -1 || socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, pair) == -1) {
        perror("socketpair setup"); return EXIT_FAILURE;
    }
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); close(pair[0]); close(pair[1]); return EXIT_FAILURE; }
    if (pid == 0) {
        char buffer[256];
        close(pair[0]);
        if (transfer_frame(pair[1], buffer, sizeof(buffer), 0) == -1) {
            perror("read command frame"); failed = 1;
        } else if (strcmp(buffer, command) != 0) {
            fprintf(stderr, "Invalid command\n"); failed = 1;
        } else {
            printf("[Child] Received complete command: %s\n", buffer);
            if (transfer_frame(pair[1], reply, sizeof(reply), 1) == -1) { perror("write reply"); failed = 1; }
        }
        if (close(pair[1]) == -1) { perror("child close socket"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    close(pair[1]);
    char response[256];
    if (transfer_frame(pair[0], command, sizeof(command), 1) == -1) { perror("write command"); failed = 1; }
    if (!failed && transfer_frame(pair[0], response, sizeof(response), 0) == -1) {
        perror("read reply frame"); failed = 1;
    }
    if (!failed && strcmp(response, reply) != 0) { fprintf(stderr, "Invalid reply\n"); failed = 1; }
    if (close(pair[0]) == -1) { perror("parent close socket"); failed = 1; }
    if (finish_child(pid, failed) != 0) failed = 1;
    if (!failed) printf("[Parent] Complete reply received; full-duplex exchange succeeded.\n");
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
