#include "include/astflux.h"

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    task_info_t tasks[64];
    int count = get_tasks(tasks, 64);

    if (count < 0) {
        printf("Error: failed to get task info\n");
        return 1;
    }

    printf("%-5s %-5s %-10s %s\n", "PID", "PPID", "STATE", "NAME");
    for (int i = 0; i < count; i++) {
        const char* state_str;
        switch (tasks[i].state) {
            case 0: state_str = "READY"; break;
            case 1: state_str = "RUNNING"; break;
            case 2: state_str = "BLOCKED"; break;
            case 3: state_str = "STOPPED"; break;
            case 4: state_str = "ZOMBIE"; break;
            case 5: state_str = "DEAD"; break;
            default: state_str = "UNKNOWN"; break;
        }
        printf("%-5d %-5d %-10s %s\n", tasks[i].id, tasks[i].parent_id, state_str, tasks[i].name);
    }

    return 0;
}
