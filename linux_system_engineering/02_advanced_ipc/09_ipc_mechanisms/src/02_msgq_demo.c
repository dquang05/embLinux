/* System V message types: enqueue before fork, then select type 20 first. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <string.h>
#include <sys/msg.h>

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


struct message { long type; char text[128]; };

int main(void) {
    /* Restore wait ownership if the invoking environment ignored SIGCHLD. */
    struct sigaction child_action = {0};
    child_action.sa_handler = SIG_DFL;
    sigemptyset(&child_action.sa_mask);
    if (sigaction(SIGCHLD, &child_action, NULL) == -1) {
        perror("SIGCHLD disposition"); return EXIT_FAILURE;
    }
    int failed = 0;
    /* IPC_PRIVATE is a special constant key; the returned ID identifies a new queue. */
    int id = msgget(IPC_PRIVATE, IPC_CREAT | 0600);
    if (id == -1) { perror("msgget"); return EXIT_FAILURE; }
    struct message msg;
    for (long type = 10; type <= 20; type += 10) {
        msg.type = type;
        snprintf(msg.text, sizeof(msg.text), "Hello from Parent (Type %ld)!", type);
        int rc;
        do { rc = msgsnd(id, &msg, strlen(msg.text) + 1, IPC_NOWAIT); }
        while (rc == -1 && errno == EINTR);
        if (rc == -1) { perror("msgsnd"); failed = 1; goto cleanup; }
    }
    /* Both messages exist before any receive: no missing-producer wait. */
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); failed = 1; goto cleanup; }
    if (pid == 0) {
        for (long type = 20; type >= 10; type -= 10) {
            ssize_t n;
            do { n = msgrcv(id, &msg, sizeof(msg.text), type, IPC_NOWAIT); }
            while (n == -1 && errno == EINTR);
            if (n <= 0 || msg.text[n - 1] != '\0') {
                if (n == -1) perror("msgrcv");
                else fprintf(stderr, "Invalid message frame\n");
                return EXIT_FAILURE;
            }
            printf("[Child] Type %ld: %s\n", msg.type, msg.text);
        }
        return EXIT_SUCCESS; /* Only parent removes the queue. */
    }
    if (finish_child(pid, 0) != 0) failed = 1;
cleanup:
    if (msgctl(id, IPC_RMID, NULL) == -1) { perror("msgctl IPC_RMID"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
