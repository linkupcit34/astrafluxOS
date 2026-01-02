#include "signal.h"
#include "task.h"
#include "log.h"
#include "syscall.h"
#include "lib/io.h"

int signal_send(uint32_t pid, int sig) {
    if (sig <= 0 || sig >= NSIG) return -1;

    task_t* target = task_get_by_id(pid);
    if (!target) return -1;

    // Add to pending signals
    target->pending_signals |= (1 << sig);

    // Handle SIGCONT: wake up stopped processes
    if (sig == SIGCONT) {
        target->pending_signals &= ~((1 << SIGSTOP) | (1 << SIGTSTP));
        if (target->state == TASK_STOPPED) {
            target->state = TASK_READY;
        }
    }

    // If task is sleeping, wake it up
    // In AstraFlux, if state is TASK_BLOCKED, we move it to TASK_READY.
    if (target->state == TASK_BLOCKED) {
        target->state = TASK_READY;
    }

    return 0;
}

void signal_handle_pending() {
    task_t* current = task_get_current();
    if (!current) return;

    // Check if we have any pending signals that are not masked
    uint32_t pending = current->pending_signals & ~current->signal_mask;
    if (pending == 0) return;

    for (int i = 1; i < NSIG; i++) {
        if (pending & (1 << i)) {
            // Check for ignore
            if (current->signal_handlers[i] == SIG_IGN) {
                current->pending_signals &= ~(1 << i);
                continue;
            }

            // Clear signal before handling
            current->pending_signals &= ~(1 << i);

            // Handle default behaviors for minimal set
            switch (i) {
                case SIGKILL:
                    log_info("Signal: Task %d killed by SIGKILL", current->id);
                    task_exit(-9);
                    break;
                case SIGTERM:
                    log_info("Signal: Task %d terminated by SIGTERM", current->id);
                    task_exit(-15);
                    break;
                case SIGCHLD:
                    // Default for SIGCHLD is ignore
                    break;
                case SIGSTOP:
                case SIGTSTP:
                    if (current->signal_handlers[i] == SIG_DFL) {
                        log_info("Signal: Task %d stopped by signal %d", current->id, i);
                        current->state = TASK_STOPPED;
                        // We need to yield here because the task is now stopped
                        task_yield();
                        // When we return here, we have been resumed by SIGCONT
                    }
                    break;
                default:
                    // Default behavior for most signals is termination
                    if (current->signal_handlers[i] == SIG_DFL) {
                        log_info("Signal: Task %d terminated by signal %d", current->id, i);
                        task_exit(-i);
                    }
                    break;
            }
        }
    }
}
