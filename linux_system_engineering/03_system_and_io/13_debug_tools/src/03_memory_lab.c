/* All sizes are finite. leak deliberately loses four initialized 256-byte blocks. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static volatile unsigned int checksum;

static unsigned char *block(size_t size) {
    unsigned char *p = malloc(size);
    if (p == NULL) { perror("malloc"); return NULL; }
    memset(p, 42, size);
    checksum += p[size-1];
    return p;
}

static int run_blocks(int leak, size_t count, size_t size) {
    unsigned char *owned[8] = {NULL};
    for (size_t i = 0; i < count; ++i) {
        owned[i] = block(size);
        if (owned[i] == NULL) {
            for (size_t j = 0; j < i; ++j) free(owned[j]);
            return 1;
        }
    }
    for (size_t i = 0; i < count; ++i) {
        if (!leak) free(owned[i]);
        owned[i] = NULL; /* leak mode intentionally discards ownership at the end. */
    }
    return 0;
}

int main(int argc, char **argv) {
    const char *mode = argc == 2 ? argv[1] : "clean";
    if (argc > 2 || (strcmp(mode, "clean") && strcmp(mode, "leak") &&
                    strcmp(mode, "churn") && strcmp(mode, "peak"))) {
        fputs("Usage: 03_memory_lab [clean|leak|churn|peak]\n", stderr); return 2;
    }
    int result = 0;
    if (strcmp(mode, "churn") == 0) {
        for (int i = 0; i < 16; ++i) {
            unsigned char *p = block(256);
            if (p == NULL) return 1;
            free(p);
        }
    } else {
        result = run_blocks(strcmp(mode, "leak") == 0,
                            strcmp(mode, "peak") == 0 ? 8 : 4,
                            strcmp(mode, "peak") == 0 ? 4096 : 256);
    }
    if (result) return result;
    if (printf("mode=%s owned_live_at_end=%d checksum=%u\n", mode,
               strcmp(mode, "leak") == 0 ? 1024 : 0, checksum) < 0 || fflush(stdout) == EOF) return 1;
    return 0;
}
