#include "include/astflux.h"

int main(int argc, char** argv) {
    if (argc < 2) {
        // Simple echo from stdin
        char buf[1024];
        int n;
        while ((n = read(0, buf, sizeof(buf))) > 0) {
            write(1, buf, n);
        }
        return 0;
    }

    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], 0);
        if (fd < 0) {
            printf("cat: %s: no such file\n", argv[i]);
            continue;
        }

        char buf[1024];
        int n;
        while ((n = read(fd, buf, sizeof(buf))) > 0) {
            write(1, buf, n);
        }
        close(fd);
    }

    return 0;
}
