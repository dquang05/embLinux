/* Anonymous shared publication and private-write isolation (COW behavior). */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <semaphore.h>
#include <string.h>
#include <sys/mman.h>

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


typedef struct { sem_t reader, writer; char message[256]; } shared_data;

int main(void) {
    /* Restore wait ownership if the invoking environment ignored SIGCHLD. */
    struct sigaction child_action = {0};
    child_action.sa_handler = SIG_DFL;
    sigemptyset(&child_action.sa_mask);
    if (sigaction(SIGCHLD, &child_action, NULL) == -1) {
        perror("SIGCHLD disposition"); return EXIT_FAILURE;
    }
    int failed = 0, reader_init = 0, writer_init = 0, joined = 1;
    shared_data *shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE,
                               MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED) { perror("shared mmap"); return EXIT_FAILURE; }
    char *private = mmap(NULL, 256, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (private == MAP_FAILED) { perror("private mmap"); failed = 1; goto cleanup; }
    strcpy(private, "Original Unmodified COW Data");
    if (sem_init(&shared->reader, 1, 0) == -1) { perror("reader sem_init"); failed = 1; goto cleanup; }
    reader_init = 1;
    if (sem_init(&shared->writer, 1, 1) == -1) { perror("writer sem_init"); failed = 1; goto cleanup; }
    writer_init = 1;
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); failed = 1; goto cleanup; }
    if (pid == 0) {
        if (acquire(&shared->writer) == -1) { perror("child acquire"); failed = 1; }
        else {
            strcpy(shared->message, "Greetings from Child via Anonymous SHM!");
            strcpy(private, "Child has privately overwritten this page!");
            printf("[Child] Private view: '%s'\n", private);
            if (sem_post(&shared->reader) == -1) { perror("child publication"); failed = 1; }
        }
        /* Only parent destroys semaphores, after confirmed child reaping. */
        if (munmap(private, 256) == -1) { perror("child private munmap"); failed = 1; }
        if (munmap(shared, sizeof(*shared)) == -1) { perror("child shared munmap"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    if (acquire(&shared->reader) == -1) { perror("parent readiness"); failed = 1; }
    else {
        printf("[Parent] Shared: '%s'\n", shared->message);
        if (strcmp(private, "Original Unmodified COW Data") != 0) {
            fprintf(stderr, "Private write isolation failed\n"); failed = 1;
        } else printf("[Parent] Private view: '%s'\n", private);
        if (sem_post(&shared->writer) == -1) { perror("parent release"); failed = 1; }
    }
    int result = finish_child(pid, failed);
    joined = result >= 0;
    if (result != 0) failed = 1;
cleanup:
    if (joined) {
        if (writer_init && sem_destroy(&shared->writer) == -1) { perror("writer sem_destroy"); failed = 1; }
        if (reader_init && sem_destroy(&shared->reader) == -1) { perror("reader sem_destroy"); failed = 1; }
    }
    if (private != MAP_FAILED && munmap(private, 256) == -1) { perror("private munmap"); failed = 1; }
    if (munmap(shared, sizeof(*shared)) == -1) { perror("shared munmap"); failed = 1; }
    if (!failed) printf("[Parent] SUCCESS: shared publication and private write isolation.\n");
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
