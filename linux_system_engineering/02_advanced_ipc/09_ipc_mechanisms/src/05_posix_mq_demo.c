/* Exclusively owned POSIX queue; priority is demonstrated among already queued messages. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <fcntl.h>
#include <mqueue.h>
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

/* O_EXCL is the ownership check: a collision is an error, never a reuse.
 * Names are identifiers, not secrets. Inherited handles allow early unlink. */
static int make_name(char *name, size_t size, const char *kind) {
    struct timespec stamp;
    if (clock_gettime(CLOCK_REALTIME, &stamp) == -1)
        return -1;
    int n = snprintf(name, size, "/emb09_%s_%ld_%lld_%ld", kind,
                     (long)getpid(), (long long)stamp.tv_sec, stamp.tv_nsec);
    if (n < 0 || (size_t)n >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}


int main(void) {
    /* Restore wait ownership if the invoking environment ignored SIGCHLD. */
    struct sigaction child_action = {0};
    child_action.sa_handler = SIG_DFL;
    sigemptyset(&child_action.sa_mask);
    if (sigaction(SIGCHLD, &child_action, NULL) == -1) {
        perror("SIGCHLD disposition"); return EXIT_FAILURE;
    }
    char name[128];
    int failed = 0, named = 0;
    mqd_t queue = (mqd_t)-1;
    struct mq_attr attr = {.mq_maxmsg = 10, .mq_msgsize = 128};
    if (make_name(name, sizeof(name), "mq") == -1) { perror("queue name"); return EXIT_FAILURE; }
    queue = mq_open(name, O_CREAT | O_EXCL | O_RDWR | O_NONBLOCK, 0600, &attr);
    if (queue == (mqd_t)-1) { perror("mq_open exclusive"); return EXIT_FAILURE; }
    named = 1;
    if (mq_unlink(name) == -1) { perror("early mq_unlink"); failed = 1; goto cleanup; }
    named = 0; /* Existing handles remain valid, with no persistent name. */
    const char *messages[2] = {"Low priority message", "High priority message"};
    const unsigned int priorities[2] = {1, 10};
    for (int i = 0; i < 2; ++i) {
        int rc;
        do { rc = mq_send(queue, messages[i], strlen(messages[i]) + 1, priorities[i]); }
        while (rc == -1 && errno == EINTR);
        if (rc == -1) { perror("mq_send"); failed = 1; goto cleanup; }
    }
    /* Queue both before fork; no sleep or unavailable-producer wait is needed. */
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); failed = 1; goto cleanup; }
    if (pid == 0) {
        char buffer[128];
        for (int i = 1; i >= 0; --i) {
            unsigned int priority;
            ssize_t n;
            do { n = mq_receive(queue, buffer, sizeof(buffer), &priority); }
            while (n == -1 && errno == EINTR);
            if (n <= 0 || buffer[n - 1] != '\0' || priority != priorities[i] ||
                strcmp(buffer, messages[i]) != 0) {
                if (n == -1) perror("mq_receive");
                else fprintf(stderr, "Invalid queue message/order\n");
                failed = 1; break;
            }
            printf("[Reader] Read: '%s' (Priority: %u)\n", buffer, priority);
        }
        if (mq_close(queue) == -1) { perror("child mq_close"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    if (finish_child(pid, 0) != 0) failed = 1;
cleanup:
    if (queue != (mqd_t)-1 && mq_close(queue) == -1) { perror("mq_close"); failed = 1; }
    if (named && mq_unlink(name) == -1) { perror("mq_unlink"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
