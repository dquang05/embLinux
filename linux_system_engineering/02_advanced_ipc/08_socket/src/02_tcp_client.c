/* This CLI accepts a port only: remote/non-loopback hosts cannot be selected. */
#include "socket_demo.h"
#include <netinet/in.h>
#include <string.h>

int main(int argc, char **argv)
{
    char *end = NULL;
    errno = 0;
    unsigned long port = argc == 2 ? strtoul(argv[1], &end, 10) : 0;
    if (argc != 2 || argv[1][0] < '0' || argv[1][0] > '9' ||
        end == argv[1] || *end != '\0' || errno == ERANGE ||
        port == 0 || port > 65535) {
        fputs("Usage: 02_tcp_client PORT (1..65535 on 127.0.0.1)\n", stderr);
        return EXIT_FAILURE;
    }
    if (demo_ignore_sigpipe() == -1) {
        perror("sigaction SIGPIPE");
        return EXIT_FAILURE;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket TCP client");
        return EXIT_FAILURE;
    }
    int result = EXIT_FAILURE;
    struct sockaddr_in server = {0};
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    server.sin_port = htons((unsigned short)port);
    if (demo_timeouts(fd) == -1) {
        perror("setsockopt TCP client timeouts");
        goto cleanup;
    }
    /* Do not blindly retry connect on EINTR: connection state may be pending.
     * For this small client, any connect error closes the socket and fails. */
    if (connect(fd, (struct sockaddr *)&server, sizeof(server)) == -1) {
        perror("connect TCP 127.0.0.1");
        goto cleanup;
    }
    if (demo_send_all(fd, DEMO_TCP_TEXT, sizeof(DEMO_TCP_TEXT) - 1) == -1) {
        perror("send TCP request");
        goto cleanup;
    }
    if (shutdown(fd, SHUT_WR) == -1) {
        perror("shutdown TCP request");
        goto cleanup;
    }
    unsigned char reply[DEMO_CAPACITY];
    size_t received;
    if (demo_receive_to_eof(fd, reply, sizeof(reply), &received) == -1) {
        perror("recv TCP echo");
        goto cleanup;
    }
    if (received != sizeof(DEMO_TCP_TEXT) - 1 ||
        memcmp(reply, DEMO_TCP_TEXT, received) != 0) {
        fputs("Unexpected TCP echo\n", stderr);
        goto cleanup;
    }
    printf("TCP client verified %zu echoed bytes.\n", received);
    result = fflush(stdout) == EOF || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
cleanup:
    return demo_close(fd, result);
}
