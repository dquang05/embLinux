/* Educational names/inodes: private directory, exclusive file, tracked links. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void) {
    char dir[] = ".links-demo-XXXXXX";
    if (mkdtemp(dir) == NULL) { perror("mkdtemp"); return 1; }
    char target[64], hard[64], soft[64];
    /* Each fixed template plus suffix fits these arrays. */
    snprintf(target, sizeof(target), "%s/target.txt", dir);
    snprintf(hard, sizeof(hard), "%s/hard.txt", dir);
    snprintf(soft, sizeof(soft), "%s/soft.txt", dir);
    int fd = -1, owned = 0, hard_owned = 0, soft_owned = 0, result = 1;
    fd = open(target, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd == -1) { perror("open target"); goto done; }
    owned = 1;
    const char data[] = "Data";
    size_t sent = 0;
    while (sent < sizeof(data)-1) {
        ssize_t n = write(fd, data+sent, sizeof(data)-1-sent);
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) { perror("write target"); goto done; }
        sent += (size_t)n;
    }
    int old = fd; fd = -1;
    if (close(old) == -1) { perror("close target"); goto done; }
    if (link(target, hard) == -1) { perror("link"); goto done; }
    hard_owned = 1;
    /* Relative target is resolved from the symlink's directory. */
    if (symlink("target.txt", soft) == -1) { perror("symlink"); goto done; }
    soft_owned = 1;
    struct stat a, b, c;
    if (lstat(target, &a) == -1 || lstat(hard, &b) == -1 || lstat(soft, &c) == -1) {
        perror("lstat"); goto done;
    }
    if (a.st_dev != b.st_dev || a.st_ino != b.st_ino || a.st_nlink != 2 || !S_ISLNK(c.st_mode)) {
        fputs("Unexpected link identity/type\n", stderr); goto done;
    }
    if (printf("Target/hard link share inode %lu; symlink has its own object.\n",
               (unsigned long)a.st_ino) < 0) goto done;
    result = 0;
done:
    if (fd != -1 && close(fd) == -1) { perror("close"); result = 1; }
    if (soft_owned && unlink(soft) == -1) { perror("unlink soft"); result = 1; }
    if (hard_owned && unlink(hard) == -1) { perror("unlink hard"); result = 1; }
    if (owned && unlink(target) == -1) { perror("unlink target"); result = 1; }
    if (rmdir(dir) == -1) { perror("rmdir"); result = 1; }
    if (fflush(stdout) == EOF) result = 1;
    return result;
}
