/* One owned loopback connection; EOF frames a request of at most 256 bytes. */
#include "socket_demo.h"
#include <netinet/in.h>
#include <string.h>

int main(int argc, char **argv)
{
    (void)argv;
    if (argc != 1) {
        fputs("Usage: 01_tcp_server\n", stderr);
        return EXIT_FAILURE;
    }
    if (demo_ignore_sigpipe() == -1) {
        perror("sigaction SIGPIPE");
        return EXIT_FAILURE;
    }
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener == -1) {
        perror("socket TCP listener");
        return EXIT_FAILURE;
    }
    int connection = -1;
    int result = EXIT_FAILURE;
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(0); /* Ask the kernel for an available port. */
    if (demo_timeouts(listener) == -1) {
        perror("setsockopt listener timeouts");
        goto cleanup;
    }
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind TCP 127.0.0.1:0");
        goto cleanup;
    }
    if (listen(listener, 1) == -1) {
        perror("listen");
        goto cleanup;
    }
    socklen_t length = sizeof(address);
    if (getsockname(listener, (struct sockaddr *)&address, &length) == -1) {
        perror("getsockname listener");
        goto cleanup;
    }
    if (printf("PORT=%u\n", (unsigned int)ntohs(address.sin_port)) < 0 ||
        fflush(stdout) == EOF) {
        fputs("stdout port announcement failed\n", stderr);
        goto cleanup;
    }
    do {
        connection = accept(listener, NULL, NULL);
    } while (connection == -1 && errno == EINTR);
    if (connection == -1) {
        perror("accept (five-second receive timeout)");
        goto cleanup;
    }
    if (demo_timeouts(connection) == -1) {
        perror("setsockopt accepted connection timeouts");
        goto cleanup;
    }
    unsigned char message[DEMO_CAPACITY];
    size_t received;
    if (demo_receive_to_eof(connection, message, sizeof(message), &received) == -1) {
        perror("recv TCP request");
        goto cleanup;
    }
    if (received != sizeof(DEMO_TCP_TEXT) - 1 ||
        memcmp(message, DEMO_TCP_TEXT, received) != 0) {
        fputs("Unexpected TCP request\n", stderr);
        goto cleanup;
    }
    if (demo_send_all(connection, message, received) == -1) {
        perror("send TCP echo");
        goto cleanup;
    }
    if (shutdown(connection, SHUT_WR) == -1) {
        perror("shutdown TCP reply");
        goto cleanup;
    }
    printf("TCP server verified and echoed %zu bytes; closing one connection.\n", received);
    result = fflush(stdout) == EOF || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
cleanup:
    result = demo_close(connection, result);
    return demo_close(listener, result);
}
