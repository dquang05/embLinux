/* Two owned UDP endpoints: each sendto/recvfrom pair handles one datagram. */
#include "socket_demo.h"
#include <netinet/in.h>
#include <string.h>

int main(void)
{
    if (demo_ignore_sigpipe() == -1) {
        perror("sigaction SIGPIPE");
        return EXIT_FAILURE;
    }
    int endpoints[2] = {-1, -1};
    struct sockaddr_in addresses[2] = {{0}, {0}};
    int result = EXIT_FAILURE;
    for (int i = 0; i < 2; ++i) {
        endpoints[i] = socket(AF_INET, SOCK_DGRAM, 0);
        if (endpoints[i] == -1) {
            perror("socket UDP");
            goto cleanup;
        }
        addresses[i].sin_family = AF_INET;
        addresses[i].sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addresses[i].sin_port = htons(0);
        if (demo_timeouts(endpoints[i]) == -1) {
            perror("setsockopt UDP timeouts");
            goto cleanup;
        }
        if (bind(endpoints[i], (struct sockaddr *)&addresses[i], sizeof(addresses[i])) == -1) {
            perror("bind UDP 127.0.0.1:0");
            goto cleanup;
        }
        socklen_t length = sizeof(addresses[i]);
        if (getsockname(endpoints[i], (struct sockaddr *)&addresses[i], &length) == -1) {
            perror("getsockname UDP");
            goto cleanup;
        }
    }
    const char *messages[] = {"first datagram", "second datagram"};
    for (size_t i = 0; i < sizeof(messages) / sizeof(messages[0]); ++i) {
        size_t size = strlen(messages[i]);
        ssize_t sent;
        do {
            sent = sendto(endpoints[0], messages[i], size, 0,
                          (struct sockaddr *)&addresses[1], sizeof(addresses[1]));
        } while (sent == -1 && errno == EINTR);
        if (sent == -1) {
            perror("sendto UDP");
            goto cleanup;
        }
        if ((size_t)sent != size) {
            fputs("Unexpected partial UDP send\n", stderr);
            goto cleanup;
        }
        unsigned char data[DEMO_CAPACITY];
        struct sockaddr_in sender = {0};
        socklen_t sender_length;
        ssize_t received;
        do {
            sender_length = sizeof(sender);
            received = recvfrom(endpoints[1], data, sizeof(data), 0,
                                (struct sockaddr *)&sender, &sender_length);
        } while (received == -1 && errno == EINTR);
        if (received == -1) {
            perror("recvfrom UDP");
            goto cleanup;
        }
        /* Zero is a valid empty datagram, not stream EOF; our known payload
         * is nonempty. The buffer exceeds these controlled message sizes. */
        if (sender_length != sizeof(sender) || sender.sin_family != AF_INET ||
            sender.sin_addr.s_addr != addresses[0].sin_addr.s_addr ||
            sender.sin_port != addresses[0].sin_port ||
            (size_t)received != size || memcmp(data, messages[i], size) != 0) {
            fputs("Unexpected UDP sender or payload\n", stderr);
            goto cleanup;
        }
        printf("UDP datagram %zu verified (%zu bytes) from 127.0.0.1:%u.\n",
               i + 1, size, (unsigned int)ntohs(sender.sin_port));
    }
    result = fflush(stdout) == EOF || ferror(stdout) ? EXIT_FAILURE : EXIT_SUCCESS;
cleanup:
    result = demo_close(endpoints[0], result);
    return demo_close(endpoints[1], result);
}
