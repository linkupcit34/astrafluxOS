#include "include/astflux.h"

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("Usage: kill <pid> [sig]\n");
        return 1;
    }

    uint32_t pid = 0;
    // Simple atoi for pid
    char* s = argv[1];
    while (*s >= '0' && *s <= '9') {
        pid = pid * 10 + (*s - '0');
        s++;
    }

    int sig = SIGTERM;
    if (argc >= 3) {
        sig = 0;
        s = argv[2];
        while (*s >= '0' && *s <= '9') {
            sig = sig * 10 + (*s - '0');
            s++;
        }
    }

    if (kill(pid, sig) < 0) {
        printf("kill: failed to send signal %d to process %d\n", sig, pid);
        return 1;
    }

    return 0;
}
