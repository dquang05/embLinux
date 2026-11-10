/** Traditional single-fork Linux daemon; see docs/01_daemon_creation.md. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

/* The only object shared with the asynchronous handler. */
static volatile sig_atomic_t running = 1;

static void stop(int sig)
{
    (void)sig;
    running = 0;
}

/* Linux /proc enumeration avoids scanning a potentially huge RLIMIT_NOFILE.
 * This single-threaded example requires procfs; no logging FD is open yet.
 * Bound enumeration, and fail rather than silently keep unknown descriptors. */
static int close_inherited(int status_fd)
{
    DIR *dir = opendir("/proc/self/fd");
    if (dir == NULL)
        return -1;
    int scan_fd = dirfd(dir);
    unsigned int count = 0;
    int error = 0;
    struct dirent *entry;
    for (;;) {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) {
            error = errno;
            break;
        }
        if (++count > 65536) {
            error = E2BIG;
            break;
        }
        char *end;
        long fd = strtol(entry->d_name, &end, 10);
        if (*end != '\0' || fd <= STDERR_FILENO || fd > INT_MAX ||
            fd == scan_fd || fd == status_fd)
            continue;
        /* Linux releases the FD even on EINTR: do not retry close(). */
        if (close((int)fd) == -1) {
            error = errno;
            break;
        }
    }
    if (closedir(dir) == -1 && error == 0)
        error = errno;
    errno = error;
    return error == 0 ? 0 : -1;
}

/* A byte is atomic on a pipe. EOF is failure, never implicit success. */
static int send_status(int fd, char status)
{
    ssize_t n;
    do {
        n = write(fd, &status, 1);
    } while (n == -1 && errno == EINTR);
    return n == 1 ? 0 : -1;
}

static void init_failed(int fd, const char *step)
{
    int error = errno;
    /* stderr may already point to /dev/null; parent also gets a failure byte. */
    dprintf(STDERR_FILENO, "%s: %s\n", step, strerror(error));
    (void)send_status(fd, 'F');
    close(fd);
    _exit(EXIT_FAILURE);
}

/* Deadline is recomputed after EINTR, so interruptions cannot reset it. */
static int await_startup(int fd)
{
    struct timespec start, now;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1)
        return -1;
    for (;;) {
        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1)
            return -1;
        long elapsed = (now.tv_sec - start.tv_sec) * 1000L +
                       (now.tv_nsec - start.tv_nsec) / 1000000L;
        if (elapsed >= 5000)
            return -1;
        struct pollfd pfd = {.fd = fd, .events = POLLIN};
        int rc = poll(&pfd, 1, (int)(5000 - elapsed));
        if (rc == -1 && errno == EINTR)
            continue;
        if (rc <= 0)
            return -1;
        if (pfd.revents & (POLLIN | POLLHUP)) {
            char status;
            ssize_t n = read(fd, &status, 1);
            if (n == -1 && errno == EINTR)
                continue;
            return n == 1 && status == 'R' ? 0 : -1;
        }
        return -1;
    }
}

int main(void)
{
    /* Own only these dispositions; inherited unrelated signals are unchanged.
     * SIGPIPE ignore makes a departed startup reader an ordinary EPIPE error.
     * Default SIGCHLD permits explicit reaping on startup failure. */
    struct sigaction sa = {0};
    if (sigemptyset(&sa.sa_mask) == -1) {
        perror("sigemptyset");
        return EXIT_FAILURE;
    }
    sa.sa_handler = stop;
    if (sigaction(SIGTERM, &sa, NULL) == -1 ||
        sigaction(SIGINT, &sa, NULL) == -1) {
        perror("stop handler");
        return EXIT_FAILURE;
    }
    sa.sa_handler = SIG_IGN;
    if (sigaction(SIGPIPE, &sa, NULL) == -1) {
        perror("SIGPIPE");
        return EXIT_FAILURE;
    }
    sa.sa_handler = SIG_DFL;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("SIGCHLD");
        return EXIT_FAILURE;
    }
    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }
    /* Reserve descriptors above stderr even if the caller closed 0, 1 or 2. */
    for (int i = 0; i < 2; ++i) {
        int fd = fcntl(pipefd[i], F_DUPFD_CLOEXEC, 3);
        if (fd == -1) {
            perror("startup descriptor");
            close(pipefd[0]);
            close(pipefd[1]);
            return EXIT_FAILURE;
        }
        close(pipefd[i]);
        pipefd[i] = fd;
    }
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        close(pipefd[0]);
        close(pipefd[1]);
        return EXIT_FAILURE;
    }
    if (pid > 0) {
        close(pipefd[1]);
        int result = await_startup(pipefd[0]);
        close(pipefd[0]);
        if (result == -1) {
            fprintf(stderr, "Daemon initialization failed or timed out.\n");
            /* This still-owned child cannot have its PID reused before wait. */
            if (kill(pid, SIGKILL) == -1 && errno != ESRCH)
                perror("kill startup child");
            while (waitpid(pid, NULL, 0) == -1) {
                if (errno != EINTR) {
                    perror("waitpid");
                    break;
                }
            }
            return EXIT_FAILURE;
        }
        printf("Daemon initialized: pid=%ld\n", (long)pid);
        return EXIT_SUCCESS;
    }
    close(pipefd[0]);
    int status_fd = pipefd[1];
    if (setsid() == -1)
        init_failed(status_fd, "setsid");
    /* Restrictive policy for any future files; no files are created here. */
    umask(077);
    if (chdir("/") == -1)
        init_failed(status_fd, "chdir");
    if (close_inherited(status_fd) == -1)
        init_failed(status_fd, "inherited descriptors (/proc required)");
    int nullfd = open("/dev/null", O_RDWR);
    if (nullfd == -1)
        init_failed(status_fd, "open /dev/null");
    for (int fd = STDIN_FILENO; fd <= STDERR_FILENO; ++fd) {
        if (dup2(nullfd, fd) == -1)
            init_failed(status_fd, "dup2");
    }
    if (nullfd > STDERR_FILENO && close(nullfd) == -1)
        init_failed(status_fd, "close /dev/null");
    sigset_t managed;
    if (sigemptyset(&managed) == -1 ||
        sigaddset(&managed, SIGTERM) == -1 ||
        sigaddset(&managed, SIGINT) == -1 ||
        sigprocmask(SIG_UNBLOCK, &managed, NULL) == -1)
        init_failed(status_fd, "unblock stop signals");
    if (!running) {
        errno = ECANCELED;
        init_failed(status_fd, "startup canceled");
    }
    /* openlog/syslog return void: delivery is not a startup guarantee.
     * Open logging only after inherited descriptor closure. */
    openlog("demo_daemon", LOG_PID, LOG_DAEMON);
    if (send_status(status_fd, 'R') == -1) {
        close(status_fd);
        closelog();
        return EXIT_FAILURE;
    }
    close(status_fd);
    syslog(LOG_INFO, "Daemon initialized and detached");
    while (running) {
        syslog(LOG_INFO, "Daemon heartbeat");
        /* A stop just before sleep can delay exit by at most this interval
         * under normal scheduling; this is not a hard real-time guarantee. */
        sleep(2);
    }
    syslog(LOG_INFO, "Daemon shutting down");
    closelog();
    return EXIT_SUCCESS;
}
