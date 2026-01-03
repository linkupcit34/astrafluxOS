#ifndef IPC_H
#define IPC_H

#include <stdint.h>

#define MAX_TASK_MESSAGES 32

typedef struct {
    uint32_t sender_id;
    uint32_t type;
    uint64_t data0;
    uint64_t data1;
    uint64_t data2;
    uint64_t data3;
} ipc_msg_t;

// Graphics Event Types (subset of IPC message types)
#define GFX_MSG_CREATE_WINDOW 0x1001
#define GFX_MSG_WINDOW_CREATED 0x1002
#define GFX_MSG_MAP_BUFFER    0x1003
#define GFX_MSG_REDRAW        0x1004
#define GFX_MSG_MOUSE_EVENT   0x1005
#define GFX_MSG_KEY_EVENT     0x1006
#define GFX_MSG_FOCUS_EVENT   0x1007

#endif
