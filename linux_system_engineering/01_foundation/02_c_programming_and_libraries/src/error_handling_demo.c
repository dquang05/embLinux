/* Educational errno diagnostics. Default ENOENT is an expected success of the
 * demonstration, not a test failure; `existing` exercises successful open. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "existing") != 0)) {
        fputs("Usage: error_handling_demo [existing]\n", stderr);
        return 2;
    }
    char dir[] = "/tmp/errno-demo-XXXXXX";
    if (mkdtemp(dir) == NULL) { perror("mkdtemp"); return 1; }
    char path[sizeof(dir) + sizeof("/input")];
    int result = 1, owned_file = 0;
    int length = snprintf(path, sizeof(path), "%s/input", dir);
    if (length < 0 || (size_t)length >= sizeof(path)) goto done;
    if (argc == 2) {
        int created = open(path, O_CREAT | O_EXCL | O_WRONLY, 0600);
        if (created == -1) { perror("create fixture"); goto done; }
        owned_file = 1;
        if (close(created) == -1) { perror("close fixture"); goto done; }
    }
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        const int saved_errno = errno; /* Before any cleanup or logging. */
        errno = saved_errno;
        perror("open (perror)");
        if (fprintf(stderr, "open (strerror): %s (errno: %d)\n",
                    strerror(saved_errno), saved_errno) < 0) goto done;
        if (argc == 1 && saved_errno == ENOENT) {
            result = 0; /* Expected missing child of our private directory. */
        }
    } else {
        /* Reachable with `existing`; an unexpected default success still fails. */
        if (close(fd) == -1) { perror("close input"); goto done; }
        if (argc == 2) result = 0;
    }
done:
    if (owned_file && unlink(path) == -1) { perror("unlink fixture"); result = 1; }
    if (rmdir(dir) == -1) { perror("rmdir fixture"); result = 1; }
    if (result == 0 && (puts("Expected open outcome verified; owned fixture removed.") == EOF ||
                        fflush(stdout) == EOF)) return 1;
    return result;
}
