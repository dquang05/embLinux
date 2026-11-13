/* One-shot POSIX shared-memory publication: data first, zero-initialized readiness semaphore. */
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


int main(void) {
    /* Restore wait ownership if the invoking environment ignored SIGCHLD. */
    struct sigaction child_action = {0};
    child_action.sa_handler = SIG_DFL;
    sigemptyset(&child_action.sa_mask);
    if (sigaction(SIGCHLD, &child_action, NULL) == -1) {
        perror("SIGCHLD disposition"); return EXIT_FAILURE;
    }
    char shm_name[128], sem_name[128];
    int failed = 0, fd = -1, shm_named = 0, sem_named = 0;
    char *memory = MAP_FAILED;
    sem_t *ready = SEM_FAILED;
    if (make_name(shm_name, sizeof(shm_name), "shm") == -1 ||
        make_name(sem_name, sizeof(sem_name), "ready") == -1) {
        perror("IPC name"); return EXIT_FAILURE;
    }
    ready = sem_open(sem_name, O_CREAT | O_EXCL, 0600, 0);
    if (ready == SEM_FAILED) { perror("sem_open exclusive"); return EXIT_FAILURE; }
    sem_named = 1;
    if (sem_unlink(sem_name) == -1) { perror("early sem_unlink"); failed = 1; goto cleanup; }
    sem_named = 0;
    fd = shm_open(shm_name, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd == -1) { perror("shm_open exclusive"); failed = 1; goto cleanup; }
    shm_named = 1;
    /* Resizing is allowed only after this invocation's exclusive creation. */
    if (ftruncate(fd, 1024) == -1) { perror("ftruncate"); failed = 1; goto cleanup; }
    memory = mmap(NULL, 1024, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (memory == MAP_FAILED) { perror("mmap"); failed = 1; goto cleanup; }
    if (shm_unlink(shm_name) == -1) { perror("early shm_unlink"); failed = 1; goto cleanup; }
    shm_named = 0;
    /* A mapping keeps the object alive without its original descriptor. */
    int close_result = close(fd);
    fd = -1; /* Linux close: do not retry a possibly reused descriptor on error. */
    if (close_result == -1) { perror("close shm fd"); failed = 1; goto cleanup; }
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); failed = 1; goto cleanup; }
    if (pid == 0) {
        if (acquire(ready) == -1) { perror("reader readiness"); failed = 1; }
        else if (memchr(memory, '\0', 1024) == NULL) {
            fprintf(stderr, "Invalid SHM text\n"); failed = 1;
        } else printf("[Reader] Read from shared memory: '%s'\n", memory);
        if (munmap(memory, 1024) == -1) { perror("child munmap"); failed = 1; }
        if (sem_close(ready) == -1) { perror("child sem_close"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    strcpy(memory, "Hello from POSIX Shared Memory!");
    if (sem_post(ready) == -1) { perror("publish readiness"); failed = 1; }
    if (finish_child(pid, failed) != 0) failed = 1;
cleanup:
    if (memory != MAP_FAILED && munmap(memory, 1024) == -1) { perror("munmap"); failed = 1; }
    if (fd != -1 && close(fd) == -1) { perror("close shm"); failed = 1; }
    if (shm_named && shm_unlink(shm_name) == -1) { perror("shm_unlink"); failed = 1; }
    if (ready != SEM_FAILED && sem_close(ready) == -1) { perror("sem_close"); failed = 1; }
    if (sem_named && sem_unlink(sem_name) == -1) { perror("sem_unlink"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
