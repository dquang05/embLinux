/* Private FIFO with bounded NUL-delimited records, independent of read boundaries. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/stat.h>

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


static int write_record(int fd, const char *record) {
    size_t length = strlen(record) + 1, sent = 0;
    while (sent < length) {
        ssize_t n = write(fd, record + sent, length - sent);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { if (n == 0) errno = EIO; return -1; }
        sent += (size_t)n;
    }
    return 0;
}

static int receive_records(int fd) {
    char chunk[128], record[256];
    const char *expected[] = {"Packet 1: System initialization",
        "Packet 2: Telemetry reading: Temp=24.5C", "Packet 3: Heartbeat ACK"};
    size_t used = 0, count = 0;
    struct timespec start, now;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) return -1;
    for (;;) {
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) return -1;
        long elapsed = (now.tv_sec - start.tv_sec) * 1000 +
                       (now.tv_nsec - start.tv_nsec) / 1000000;
        if (elapsed >= 3000) { errno = ETIMEDOUT; return -1; }
        struct pollfd event = {.fd = fd, .events = POLLIN};
        int rc = poll(&event, 1, (int)(3000 - elapsed));
        if (rc == -1 && errno == EINTR) continue;
        if (rc < 0) return -1;
        if (rc == 0) { errno = ETIMEDOUT; return -1; }
        if (event.revents & (POLLERR | POLLNVAL)) { errno = EIO; return -1; }
        ssize_t n = read(fd, chunk, sizeof(chunk));
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (n < 0) return -1;
        if (n == 0) {
            if (used != 0 || count != 3) { errno = EPROTO; return -1; }
            return 0;
        }
        for (ssize_t i = 0; i < n; ++i) {
            if (chunk[i] == '\0') {
                record[used] = '\0';
                if (count >= 3 || strcmp(record, expected[count]) != 0) {
                    errno = EPROTO; return -1;
                }
                printf("[Reader] Received: '%s'\n", record);
                ++count; used = 0;
            } else {
                if (used == sizeof(record) - 1) { errno = EMSGSIZE; return -1; }
                record[used++] = chunk[i];
            }
        }
    }
}

int main(void) {
    /* Restore wait ownership if the invoking environment ignored SIGCHLD. */
    struct sigaction child_action = {0};
    child_action.sa_handler = SIG_DFL;
    sigemptyset(&child_action.sa_mask);
    if (sigaction(SIGCHLD, &child_action, NULL) == -1) {
        perror("SIGCHLD disposition"); return EXIT_FAILURE;
    }
    char directory[] = "/tmp/emb09_fifo_XXXXXX", path[128];
    int failed = 0, created = 0, reader = -1;
    if (ignore_sigpipe() == -1) { perror("SIGPIPE policy"); return EXIT_FAILURE; }
    if (mkdtemp(directory) == NULL) { perror("mkdtemp"); return EXIT_FAILURE; }
    int length = snprintf(path, sizeof(path), "%s/channel", directory);
    if (length < 0 || (size_t)length >= sizeof(path)) { failed = 1; goto cleanup; }
    if (mkfifo(path, 0600) == -1) { perror("mkfifo"); failed = 1; goto cleanup; }
    created = 1;
    /* Open before fork so writer setup cannot wait for a failed reader open.
     * Nonblocking read plus poll bounds waiting if the writer dies before open. */
    reader = open(path, O_RDONLY | O_NONBLOCK);
    if (reader == -1) { perror("open FIFO reader"); failed = 1; goto cleanup; }
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); failed = 1; goto cleanup; }
    if (pid == 0) {
        close(reader);
        int writer = open(path, O_WRONLY | O_NONBLOCK);
        if (writer == -1) { perror("open FIFO writer"); return EXIT_FAILURE; }
        const char *messages[] = {"Packet 1: System initialization",
            "Packet 2: Telemetry reading: Temp=24.5C", "Packet 3: Heartbeat ACK"};
        /* All 96 bytes fit Linux's minimum pipe capacity. EAGAIN is failure,
         * never a spin; these bounded frames do not require pacing sleeps. */
        for (size_t i = 0; i < 3; ++i) {
            if (write_record(writer, messages[i]) == -1) { perror("write FIFO"); failed = 1; break; }
        }
        if (close(writer) == -1) { perror("close FIFO writer"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS; /* No pathname cleanup here. */
    }
    if (receive_records(reader) == -1) { perror("receive FIFO frames"); failed = 1; }
    if (finish_child(pid, failed) != 0) failed = 1;
cleanup:
    if (reader != -1 && close(reader) == -1) { perror("close FIFO reader"); failed = 1; }
    if (created && unlink(path) == -1) { perror("unlink owned FIFO"); failed = 1; }
    if (rmdir(directory) == -1) { perror("rmdir owned directory"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
