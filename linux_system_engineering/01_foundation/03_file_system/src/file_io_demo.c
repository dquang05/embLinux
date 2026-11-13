/* Educational complete byte transfer; only the mkstemp-created file is owned. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void) {
    char path[] = ".file-io-XXXXXX";
    int fd = mkstemp(path);
    if (fd == -1) { perror("mkstemp"); return 1; }
    int result = 1;
    const char payload[] = "Hello, Linux File System!";
    char received[sizeof(payload)];
    size_t used = 0;
    while (used < sizeof(payload)-1) {
        ssize_t n = write(fd, payload+used, sizeof(payload)-1-used);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { perror("write payload"); goto done; }
        used += (size_t)n;
    }
    if (lseek(fd, 0, SEEK_SET) == -1) { perror("lseek"); goto done; }
    used = 0;
    for (;;) {
        ssize_t n = read(fd, received+used, sizeof(received)-used);
        if (n == -1 && errno == EINTR) continue;
        if (n == -1) { perror("read"); goto done; }
        if (n == 0) break;
        used += (size_t)n;
        if (used == sizeof(received)) { fputs("Oversized payload\n", stderr); goto done; }
    }
    if (used != sizeof(payload)-1 || memcmp(received, payload, used) != 0) {
        fputs("Unexpected payload\n", stderr); goto done;
    }
    received[used] = '\0';
    if (printf("Verified %zu bytes: %s\n", used, received) < 0) goto done;
    result = 0;
done:
    /* Linux close errors are reported, never retried on the same integer. */
    if (close(fd) == -1) { perror("close"); result = 1; }
    if (unlink(path) == -1) { perror("unlink owned file"); result = 1; }
    if (fflush(stdout) == EOF) result = 1;
    return result;
}
