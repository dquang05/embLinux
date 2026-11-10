/* Anonymous AF_UNIX stream pair: no paths, unlink, fork or background task. */
#include "socket_demo.h"
#include <string.h>

int main(void)
{
    if (demo_ignore_sigpipe() == -1) {
        perror("sigaction SIGPIPE");
        return EXIT_FAILURE;
    }
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == -1) {
        perror("socketpair AF_UNIX");
        return EXIT_FAILURE;
    }
    int result = EXIT_FAILURE;
    const char message[] = "hello over UNIX";
    unsigned char data[DEMO_CAPACITY], reply[DEMO_CAPACITY];
    size_t size, reply_size;
    if (demo_timeouts(pair[0]) == -1 || demo_timeouts(pair[1]) == -1) {
        perror("setsockopt UNIX timeouts");
        goto cleanup;
    }
    /* A tiny message fits normal socket buffers; timeouts handle a stalled
     * operation. This is not a large-message single-threaded relay design. */
    if (demo_send_all(pair[0], message, sizeof(message) - 1) == -1) {
        perror("send UNIX request");
        goto cleanup;
    }
    if (shutdown(pair[0], SHUT_WR) == -1) {
        perror("shutdown UNIX request");
        goto cleanup;
    }
    if (demo_receive_to_eof(pair[1], data, sizeof(data), &size) == -1) {
        perror("recv UNIX request");
        goto cleanup;
    }
    if (size != sizeof(message) - 1 || memcmp(data, message, size) != 0) {
        fputs("Unexpected UNIX request\n", stderr);
        goto cleanup;
    }
    if (demo_send_all(pair[1], data, size) == -1) {
        perror("send UNIX echo");
        goto cleanup;
    }
    if (shutdown(pair[1], SHUT_WR) == -1) {
        perror("shutdown UNIX echo");
        goto cleanup;
    }
    if (demo_receive_to_eof(pair[0], reply, sizeof(reply), &reply_size) == -1) {
        perror("recv UNIX echo");
        goto cleanup;
    }
    if (reply_size != sizeof(message) - 1 || memcmp(reply, message, reply_size) != 0) {
        fputs("Unexpected UNIX echo\n", stderr);
        goto cleanup;
    }
    printf("UNIX socketpair verified %zu echoed bytes.\n", reply_size);
    result = fflush(stdout) == EOF || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
cleanup:
    result = demo_close(pair[0], result);
    return demo_close(pair[1], result);
}
