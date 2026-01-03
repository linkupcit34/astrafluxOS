#ifndef LIBGFX_H
#define LIBGFX_H

#include <stdint.h>
#include <stddef.h>

#define SYS_FB_GET_INFO 21
#define SYS_SHMGET 22
#define SYS_SHMAT  23
#define SYS_SHMDT  24
#define SYS_SHMCTL 25
#define SYS_MSG_SEND 26
#define SYS_MSG_RECV 27
#define SYS_GET_PID_BY_NAME 28

typedef struct {
    uint64_t address;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t bpp;
} fb_info_t;

typedef struct {
    uint32_t sender_id;
    uint32_t type;
    uint64_t data0;
    uint64_t data1;
    uint64_t data2;
    uint64_t data3;
} gfx_msg_t;

// Graphics Event Types
#define GFX_MSG_CREATE_WINDOW  0x1001 // data0=width, data1=height -> response: GFX_MSG_WINDOW_CREATED (data0=shmid, data1=win_id)
#define GFX_MSG_WINDOW_CREATED 0x1002 
#define GFX_MSG_MAP_BUFFER     0x1003 // data0=shmid
#define GFX_MSG_REDRAW         0x1004 // data0=win_id
#define GFX_MSG_MOUSE_EVENT    0x1005 // data0=x, data1=y, data2=buttons
#define GFX_MSG_KEY_EVENT      0x1006 // data0=keycode, data1=state

// IPC Constants
#define IPC_PRIVATE 0
#define IPC_RMID    0

static inline int gfx_shmdt(const void* addr) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_SHMDT), "D"(addr) : "rcx", "r11", "memory");
    return (int)ret;
}

static inline int gfx_shmctl(int shmid, int cmd, void* buf) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_SHMCTL), "D"(shmid), "S"(cmd), "d"(buf) : "rcx", "r11", "memory");
    return (int)ret;
}

static inline int gfx_get_fb_info(fb_info_t* info) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_FB_GET_INFO), "D"(info) : "rcx", "r11", "memory");
    return (int)ret;
}

static inline int gfx_shmget(int key, size_t size, int flags) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_SHMGET), "D"(key), "S"(size), "d"(flags) : "rcx", "r11", "memory");
    return (int)ret;
}

static inline void* gfx_shmat(int shmid, void* addr, int flags) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_SHMAT), "D"(shmid), "S"(addr), "d"(flags) : "rcx", "r11", "memory");
    return (void*)ret;
}

static inline int gfx_msg_send(uint32_t dest_pid, gfx_msg_t* msg) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_MSG_SEND), "D"((uint64_t)dest_pid), "S"(msg) : "rcx", "r11", "memory");
    return (int)ret;
}

static inline int gfx_msg_recv(gfx_msg_t* msg, int block) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_MSG_RECV), "D"(msg), "S"((uint64_t)block) : "rcx", "r11", "memory");
    return (int)ret;
}

static inline int gfx_get_pid_by_name(const char* name) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"((uint64_t)SYS_GET_PID_BY_NAME), "D"(name) : "rcx", "r11", "memory");
    return (int)ret;
}

#endif
