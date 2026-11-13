/* Finite standalone Linux lesson: watch only our directory, reap only our child.
 * no-event/child-fail are explicit negative exercises; default expects IN_CREATE.
 * Internal budgets are not hard realtime bounds; use an external supervisor. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int64_t now_ms(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t) == -1) return -1;
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static int produce(int directory) {
    int fd = openat(directory, "event.txt", O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd == -1) return 1;
    const char data[] = "Trigger event\n";
    size_t sent = 0;
    int result = 0;
    while (sent < sizeof(data)-1) {
        ssize_t n = write(fd, data+sent, sizeof(data)-1-sent);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { result = 1; break; }
        sent += (size_t)n;
    }
    if (close(fd) == -1) result = 1;
    return result;
}

int main(int argc, char **argv) {
    const char *mode = argc == 2 ? argv[1] : "normal";
    if (argc > 2 || (strcmp(mode, "normal") && strcmp(mode, "no-event") && strcmp(mode, "child-fail"))) {
        fputs("Usage: inotify_demo [normal|no-event|child-fail]\n", stderr); return 2;
    }
    /* Exact reaping requires a standalone process with ordinary SIGCHLD policy. */
    struct sigaction sa = {0}; sa.sa_handler = SIG_DFL;
    if (sigemptyset(&sa.sa_mask) == -1 || sigaction(SIGCHLD, &sa, NULL) == -1) { perror("SIGCHLD"); return 1; }
    char dir[] = ".inotify-demo-XXXXXX";
    if (mkdtemp(dir) == NULL) { perror("mkdtemp"); return 1; }
    int directory = -1, notify = -1, result = 1, event_seen = 0, child_done = 0;
    pid_t child = -1;
    int status = 0;
    directory = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (directory == -1) { perror("open directory"); goto done; }
    notify = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (notify == -1) { perror("inotify_init1"); goto done; }
    if (inotify_add_watch(notify, dir, IN_CREATE) == -1) { perror("inotify_add_watch"); goto done; }
    int64_t start = now_ms();
    if (start == -1) { perror("clock_gettime"); goto done; }
    child = fork();
    if (child == -1) { perror("fork"); goto done; }
    if (child == 0) {
        int failed = close(notify) == -1;
        if (strcmp(mode, "child-fail") == 0) failed = 1;
        else if (strcmp(mode, "normal") == 0 && produce(directory)) failed = 1;
        if (close(directory) == -1) failed = 1;
        _exit(failed ? 1 : 0);
    }
    for (;;) {
        if (!child_done) {
            pid_t got = waitpid(child, &status, WNOHANG);
            if (got == -1 && errno != EINTR) { perror("waitpid"); goto done; }
            if (got == child) {
                child_done = 1; child = -1;
                if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) { fputs("Child failed\n", stderr); goto done; }
            }
        }
        if (event_seen && child_done) { result = 0; break; }
        int64_t now = now_ms();
        if (now == -1) { perror("clock_gettime"); goto done; }
        if (now - start >= 3000) { fputs("Timed out waiting for owned event/child\n", stderr); goto done; }
        struct pollfd p = {notify, POLLIN, 0};
        int ready = poll(&p, 1, 50);
        if (ready == -1 && errno == EINTR) continue;
        if (ready == -1) { perror("poll"); goto done; }
        if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) { fputs("inotify descriptor failure\n", stderr); goto done; }
        if (!(p.revents & POLLIN)) continue;
        char buffer[4096];
        ssize_t n = read(notify, buffer, sizeof(buffer));
        if (n == -1 && (errno == EINTR || errno == EAGAIN)) continue;
        if (n <= 0) { fputs("inotify read failed\n", stderr); goto done; }
        size_t offset = 0;
        while (offset < (size_t)n) {
            struct inotify_event event;
            if ((size_t)n-offset < sizeof(event)) { fputs("Truncated event header\n", stderr); goto done; }
            /* Copy header: no alignment assumption about a char buffer. */
            memcpy(&event, buffer+offset, sizeof(event));
            if (event.len > (size_t)n-offset-sizeof(event)) { fputs("Truncated event name\n", stderr); goto done; }
            const char *name = buffer+offset+sizeof(event);
            if (event.mask & (IN_Q_OVERFLOW | IN_IGNORED | IN_UNMOUNT)) { fputs("Lost watch/events\n", stderr); goto done; }
            if (event.len && memchr(name, '\0', event.len) && strcmp(name, "event.txt") == 0 && (event.mask & IN_CREATE)) event_seen = 1;
            offset += sizeof(event)+event.len;
        }
    }
done:
    if (child > 0) {
        /* Only an unreaped child is owned; no unrelated PID/group is signalled. */
        if (kill(child, SIGKILL) == -1 && errno != ESRCH) { perror("kill child"); result = 1; }
        pid_t got;
        do { got = waitpid(child, &status, 0); } while (got == -1 && errno == EINTR);
        if (got == -1) { perror("reap child"); result = 1; }
    }
    if (notify != -1 && close(notify) == -1) { perror("close watch"); result = 1; }
    /* This private directory contains only our child's possible fixture. */
    if (directory != -1) {
        if (unlinkat(directory, "event.txt", 0) == -1 && errno != ENOENT) { perror("unlink event"); result = 1; }
        if (close(directory) == -1) { perror("close directory"); result = 1; }
    }
    if (rmdir(dir) == -1) { perror("rmdir"); result = 1; }
    if (result == 0 && (puts("Verified owned IN_CREATE and successful exact-child completion.") == EOF || fflush(stdout) == EOF)) result = 1;
    return result;
}
