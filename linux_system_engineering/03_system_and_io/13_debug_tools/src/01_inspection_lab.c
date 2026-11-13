/* Safe breakpoint/stack exercise; abort is explicit and opt-in. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int parse_reading(const char *text, int *reading) {
    char *end;
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno || end == text || *end != '\0' || value < 0 || value > 1000) return -1;
    *reading = (int)value;
    return 0;
}

int inspect_reading(int reading) {
    int calibration = 7;
    int corrected = reading + calibration;
    return corrected; /* Break here or step from function entry to inspect locals. */
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "abort") == 0) {
        fputs("Opt-in deliberate abort; use a supervised disposable process.\n", stderr);
        abort();
    }
    int reading;
    if (argc > 2 || parse_reading(argc == 2 ? argv[1] : "35", &reading) == -1) {
        fputs("Usage: 01_inspection_lab [0..1000|abort]\n", stderr);
        return 2;
    }
    int result = inspect_reading(reading);
    if (printf("reading=%d corrected=%d\n", reading, result) < 0 || fflush(stdout) == EOF) return 1;
    return 0;
}
