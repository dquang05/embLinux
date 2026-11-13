/* Exclusive named semaphore; early unlink and inherited handles avoid a stale name. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <fcntl.h>
#include <semaphore.h>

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

/* Keep the same absolute realtime deadline on EINTR. A backward wall-clock
 * adjustment can extend this POSIX timeout; the parent has its own watchdog. */
static int acquire(sem_t *sem) {
    struct timespec until;
    if (clock_gettime(CLOCK_REALTIME, &until) == -1)
        return -1;
    until.tv_sec += 3;
    int rc;
    do { rc = sem_timedwait(sem, &until); } while (rc == -1 && errno == EINTR);
    return rc;
}


static int work(sem_t *sem, const char *who) {
    if (acquire(sem) == -1) { perror("sem_timedwait"); return 1; }
    printf("[%s] Acquired semaphore; doing work.\n", who);
    /* Only a successful acquisition is matched by a release. */
    if (sem_post(sem) == -1) { perror("sem_post"); return 1; }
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
    if (make_name(name, sizeof(name), "sem") == -1) { perror("semaphore name"); return EXIT_FAILURE; }
    sem_t *sem = sem_open(name, O_CREAT | O_EXCL, 0600, 1);
    if (sem == SEM_FAILED) { perror("sem_open exclusive"); return EXIT_FAILURE; }
    named = 1;
    if (sem_unlink(name) == -1) { perror("early sem_unlink"); failed = 1; goto cleanup; }
    named = 0;
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); failed = 1; goto cleanup; }
    if (pid == 0) {
        failed = work(sem, "Child");
        if (sem_close(sem) == -1) { perror("child sem_close"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    failed = work(sem, "Parent");
    if (finish_child(pid, failed) != 0) failed = 1;
cleanup:
    if (sem_close(sem) == -1) { perror("sem_close"); failed = 1; }
    if (named && sem_unlink(name) == -1) { perror("sem_unlink"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
