/* System V shared-memory publication using writer/reader semaphore tokens. */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <string.h>
#include <sys/shm.h>
#include <sys/sem.h>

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

union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

/* Linux semtimedop uses a relative timeout. Recompute it against the same
 * monotonic deadline after EINTR rather than restarting a full timeout. */
static int change_sem(int semid, unsigned short number, short delta, short flags) {
    struct timespec until, now, left;
    struct sembuf op = {number, delta, flags};
    if (clock_gettime(CLOCK_MONOTONIC, &until) == -1)
        return -1;
    until.tv_sec += 3;
    for (;;) {
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1)
            return -1;
        left.tv_sec = until.tv_sec - now.tv_sec;
        left.tv_nsec = until.tv_nsec - now.tv_nsec;
        if (left.tv_nsec < 0) { --left.tv_sec; left.tv_nsec += 1000000000; }
        if (left.tv_sec < 0) { errno = ETIMEDOUT; return -1; }
        if (semtimedop(semid, &op, 1, &left) == 0)
            return 0;
        if (errno != EINTR)
            return -1;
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
    int failed = 0, shmid = -1, semid = -1;
    char *memory = (void *)-1;
    shmid = shmget(IPC_PRIVATE, 1024, IPC_CREAT | 0600);
    if (shmid == -1) { perror("shmget"); return EXIT_FAILURE; }
    semid = semget(IPC_PRIVATE, 2, IPC_CREAT | 0600);
    if (semid == -1) { perror("semget"); failed = 1; goto cleanup; }
    unsigned short values[2] = {1, 0};
    union semun arg = {.array = values};
    if (semctl(semid, 0, SETALL, arg) == -1) { perror("SETALL"); failed = 1; goto cleanup; }
    memory = shmat(shmid, NULL, 0);
    if (memory == (void *)-1) { perror("shmat"); failed = 1; goto cleanup; }
    pid_t pid = fork();
    if (pid == -1) { perror("fork"); failed = 1; goto cleanup; }
    if (pid == 0) {
        if (change_sem(semid, 1, -1, 0) == -1) {
            perror("reader reserve"); failed = 1;
        } else {
            /* Successful reader-token acquisition publishes the writer's data. */
            printf("[Reader] Read from shared memory: %s\n", memory);
            if (change_sem(semid, 0, 1, 0) == -1) { perror("reader release"); failed = 1; }
        }
        if (shmdt(memory) == -1) { perror("child shmdt"); failed = 1; }
        return failed ? EXIT_FAILURE : EXIT_SUCCESS;
    }
    if (change_sem(semid, 0, -1, 0) == -1) {
        perror("writer reserve"); failed = 1;
    } else {
        strcpy(memory, "Hello from Writer Process via Shared Memory!");
        if (change_sem(semid, 1, 1, 0) == -1) { perror("writer publish"); failed = 1; }
    }
    if (finish_child(pid, failed) != 0) failed = 1;
cleanup:
    if (memory != (void *)-1 && shmdt(memory) == -1) { perror("shmdt"); failed = 1; }
    if (semid != -1 && semctl(semid, 0, IPC_RMID) == -1) { perror("sem IPC_RMID"); failed = 1; }
    if (shmctl(shmid, IPC_RMID, NULL) == -1) { perror("shm IPC_RMID"); failed = 1; }
    return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
