#include "include/astflux.h"

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    mem_info_t info;
    if (get_mem_info(&info) < 0) {
        printf("Error: failed to get memory info\n");
        return 1;
    }

    printf("Memory Status:\n");
    printf("  Total: %llu KB (%llu MB)\n",
           (unsigned long long)(info.total / 1024),
           (unsigned long long)(info.total / (1024 * 1024)));
    printf("  Used:  %llu KB (%llu MB)\n",
           (unsigned long long)(info.used / 1024),
           (unsigned long long)(info.used / (1024 * 1024)));
    printf("  Free:  %llu KB (%llu MB)\n",
           (unsigned long long)(info.free / 1024),
           (unsigned long long)(info.free / (1024 * 1024)));

    return 0;
}
