#include "../include/astflux.h"

int af_errno = 0;
static int af_log_enabled = 1;

void af_set_errno(int err) {
    af_errno = err;
}

int af_get_errno(void) {
    return af_errno;
}

void af_enable_logging(int enable) {
    af_log_enabled = enable ? 1 : 0;
}

static void af_log_write_raw(const char* prefix, const char* msg) {
    if (!af_log_enabled) return;
    char buf[256];
    size_t prefix_len = strlen(prefix);
    size_t msg_len = strlen(msg);
    size_t total = 0;
    if (prefix_len + msg_len + 2 > sizeof(buf)) {
        if (prefix_len >= sizeof(buf) - 2) {
            prefix_len = sizeof(buf) - 2;
            msg_len = 0;
        } else {
            msg_len = sizeof(buf) - prefix_len - 2;
        }
    }
    for (size_t i = 0; i < prefix_len; i++) buf[total++] = prefix[i];
    for (size_t i = 0; i < msg_len; i++) buf[total++] = msg[i];
    buf[total++] = '\n';
    buf[total] = '\0';
    syscall3(SYS_WRITE, 2, (uint64_t)buf, (uint64_t)total);
}

static int64_t af_handle_syscall_ret(const char* name, int64_t ret) {
    if (ret < 0) {
        int err = (int)(-ret);
        af_errno = err;
        af_log_write_raw("userland error in ", name);
        return -1;
    }
    af_errno = AF_ERR_OK;
    return ret;
}

/* --- Syscall Wrappers --- */

int64_t syscall0(uint64_t n) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n) : "rcx", "r11", "memory");
    return ret;
}

int64_t syscall1(uint64_t n, uint64_t a1) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n), "D"(a1) : "rcx", "r11", "memory");
    return ret;
}

int64_t syscall2(uint64_t n, uint64_t a1, uint64_t a2) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n), "D"(a1), "S"(a2) : "rcx", "r11", "memory");
    return ret;
}

int64_t syscall3(uint64_t n, uint64_t a1, uint64_t a2, uint64_t a3) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n), "D"(a1), "S"(a2), "d"(a3) : "rcx", "r11", "memory");
    return ret;
}

/* --- Standard Library Functions --- */

void* memset(void* dest, int ch, size_t count) {
    uint8_t* p = dest;
    while (count--) *p++ = (uint8_t)ch;
    return dest;
}

void* memcpy(void* dest, const void* src, size_t count) {
    uint8_t* d = dest;
    const uint8_t* s = src;
    while (count--) *d++ = *s++;
    return dest;
}

size_t strlen(const char* s) {
    size_t len = 0;
    while (s[len]) len++;
    return len;
}

int strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) { s1++; s2++; }
    return *(uint8_t*)s1 - *(uint8_t*)s2;
}

char* strcpy(char* dest, const char* src) {
    char* d = dest;
    while ((*d++ = *src++));
    return dest;
}

char* strncpy(char* dest, const char* src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++)
        dest[i] = src[i];
    for (; i < n; i++)
        dest[i] = '\0';
    return dest;
}

char* strrchr(const char* s, int c) {
    const char* last = NULL;
    do {
        if (*s == (char)c) last = s;
    } while (*s++);
    return (char*)last;
}

char* strchr(const char* s, int c) {
    while (*s != (char)c) {
        if (!*s++) return 0;
    }
    return (char*)s;
}

void print(const char* s) {
    syscall3(SYS_WRITE, 1, (uint64_t)s, strlen(s));
}

void exit(int code) {
    syscall1(SYS_EXIT, (uint64_t)code);
    while (1);
}

uint32_t getpid(void) {
    int64_t ret = syscall0(SYS_GETPID);
    ret = af_handle_syscall_ret("getpid", ret);
    if (ret < 0) return 0;
    return (uint32_t)ret;
}

uint32_t getppid(void) {
    int64_t ret = syscall0(SYS_GETPPID);
    ret = af_handle_syscall_ret("getppid", ret);
    if (ret < 0) return 0;
    return (uint32_t)ret;
}

int get_tasks(task_info_t* buf, int count) {
    if (!buf || count <= 0) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "get_tasks");
        return -1;
    }
    int64_t ret = syscall2(SYS_GET_TASKS, (uint64_t)buf, (uint64_t)count);
    return (int)af_handle_syscall_ret("get_tasks", ret);
}

int get_mem_info(mem_info_t* info) {
    if (!info) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "get_mem_info");
        return -1;
    }
    int64_t ret = syscall1(SYS_MEM_INFO, (uint64_t)info);
    return (int)af_handle_syscall_ret("get_mem_info", ret);
}

int sleep_ms(uint64_t ms) {
    int64_t ret = syscall1(SYS_SLEEP_MS, ms);
    return (int)af_handle_syscall_ret("sleep_ms", ret);
}

int fork(void) {
    int64_t ret = syscall0(SYS_FORK);
    return (int)af_handle_syscall_ret("fork", ret);
}

int exec(const char* path, char* const argv[]) {
    if (!path) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "exec");
        return -1;
    }
    int64_t ret = syscall2(SYS_EXEC, (uint64_t)path, (uint64_t)argv);
    return (int)af_handle_syscall_ret("exec", ret);
}

int wait(int pid, int* status) {
    int64_t ret = syscall2(SYS_WAIT, (uint64_t)pid, (uint64_t)status);
    return (int)af_handle_syscall_ret("wait", ret);
}

int open(const char* path, int flags) {
    if (!path) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "open");
        return -1;
    }
    int64_t ret = syscall2(SYS_OPEN, (uint64_t)path, (uint64_t)flags);
    return (int)af_handle_syscall_ret("open", ret);
}

int read(int fd, void* buf, size_t count) {
    if (!buf && count > 0) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "read");
        return -1;
    }
    if (count == 0) return 0;
    int64_t ret = syscall3(SYS_READ, (uint64_t)fd, (uint64_t)buf, (uint64_t)count);
    return (int)af_handle_syscall_ret("read", ret);
}

int write(int fd, const void* buf, size_t count) {
    if (!buf && count > 0) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "write");
        return -1;
    }
    if (count == 0) return 0;
    int64_t ret = syscall3(SYS_WRITE, (uint64_t)fd, (uint64_t)buf, (uint64_t)count);
    return (int)af_handle_syscall_ret("write", ret);
}

int close(int fd) {
    int64_t ret = syscall1(SYS_CLOSE, (uint64_t)fd);
    return (int)af_handle_syscall_ret("close", ret);
}

int chdir(const char* path) {
    if (!path) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "chdir");
        return -1;
    }
    int64_t ret = syscall1(SYS_CHDIR, (uint64_t)path);
    return (int)af_handle_syscall_ret("chdir", ret);
}

int getcwd(char* buf, size_t size) {
    if (!buf || size == 0) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "getcwd");
        return -1;
    }
    int64_t ret = syscall2(SYS_GETCWD, (uint64_t)buf, (uint64_t)size);
    return (int)af_handle_syscall_ret("getcwd", ret);
}

int pipe(int fds[2]) {
    if (!fds) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "pipe");
        return -1;
    }
    int64_t ret = syscall1(SYS_PIPE, (uint64_t)fds);
    return (int)af_handle_syscall_ret("pipe", ret);
}

int dup2(int oldfd, int newfd) {
    int64_t ret = syscall2(SYS_DUP2, (uint64_t)oldfd, (uint64_t)newfd);
    return (int)af_handle_syscall_ret("dup2", ret);
}

/* --- Signals --- */

int kill(uint32_t pid, int sig) {
    int64_t ret = syscall2(SYS_KILL, pid, sig);
    return (int)af_handle_syscall_ret("kill", ret);
}

sighandler_t signal(int sig, sighandler_t handler) {
    int64_t ret = syscall2(SYS_SIGNAL, sig, (uint64_t)handler);
    if (ret < 0) {
        af_handle_syscall_ret("signal", ret);
        return SIG_ERR;
    }
    return handler;
}

int set_foreground(uint32_t pid) {
    int64_t ret = syscall1(SYS_SET_FOREGROUND, pid);
    return (int)af_handle_syscall_ret("set_foreground", ret);
}

/* --- Memory Management --- */

typedef struct malloc_block {
    size_t size;
    int is_free;
    struct malloc_block* next;
} malloc_block_t;

#define BLOCK_SIZE sizeof(malloc_block_t)
static malloc_block_t* free_list = NULL;

void* sbrk(intptr_t increment) {
    uint64_t current_brk = syscall1(SYS_BRK, 0);
    if (current_brk == (uint64_t)-1) {
        af_set_errno(AF_ERR_UNKNOWN);
        af_log_write_raw("userland error in ", "sbrk");
        return (void*)-1;
    }
    if (increment == 0) {
        af_set_errno(AF_ERR_OK);
        return (void*)current_brk;
    }
    uint64_t new_brk = syscall1(SYS_BRK, current_brk + increment);
    if (new_brk == (uint64_t)-1) {
        af_set_errno(AF_ERR_NOMEM);
        af_log_write_raw("userland error in ", "sbrk");
        return (void*)-1;
    }
    af_set_errno(AF_ERR_OK);
    return (void*)current_brk;
}

static malloc_block_t* request_space(malloc_block_t* last, size_t size) {
    malloc_block_t* block = sbrk(0);
    void* request = sbrk(size + BLOCK_SIZE);
    
    if (request == (void*)-1) return NULL;
    
    if (last) last->next = block;
    
    block->size = size;
    block->next = NULL;
    block->is_free = 0;
    return block;
}

static malloc_block_t* find_free_block(malloc_block_t** last, size_t size) {
    malloc_block_t* current = free_list;
    while (current && !(current->is_free && current->size >= size)) {
        *last = current;
        current = current->next;
    }
    return current;
}

void* malloc(size_t size) {
    malloc_block_t* block;
    
    if (size == 0) {
        af_set_errno(AF_ERR_INVAL);
        return NULL;
    }
    
    // Align size to 8 bytes
    size = (size + 7) & ~7;
    
    if (!free_list) {
        block = request_space(NULL, size);
        if (!block) {
            af_set_errno(AF_ERR_NOMEM);
            af_log_write_raw("userland error in ", "malloc");
            return NULL;
        }
        free_list = block;
    } else {
        malloc_block_t* last = free_list;
        block = find_free_block(&last, size);
        if (!block) {
            block = request_space(last, size);
            if (!block) {
                af_set_errno(AF_ERR_NOMEM);
                af_log_write_raw("userland error in ", "malloc");
                return NULL;
            }
        } else {
            block->is_free = 0;
            // Optionally split the block here if it's too large
            if (block->size >= size + BLOCK_SIZE + 8) {
                malloc_block_t* new_block = (malloc_block_t*)((uint8_t*)block + BLOCK_SIZE + size);
                new_block->size = block->size - size - BLOCK_SIZE;
                new_block->is_free = 1;
                new_block->next = block->next;
                block->size = size;
                block->next = new_block;
            }
        }
    }
    
    af_set_errno(AF_ERR_OK);
    return (void*)(block + 1);
}

void free(void* ptr) {
    if (!ptr) return;
    
    malloc_block_t* block = (malloc_block_t*)ptr - 1;
    block->is_free = 1;
    
    // Simple coalescing: merge with next block if it's free
    if (block->next && block->next->is_free) {
        block->size += BLOCK_SIZE + block->next->size;
        block->next = block->next->next;
    }
    
    // Note: To coalesce with previous, we'd need a doubly linked list
    // or to re-scan from head. For now, this is enough to reuse memory.
}

void* realloc(void* ptr, size_t size) {
    if (!ptr) return malloc(size);
    
    malloc_block_t* block = (malloc_block_t*)ptr - 1;
    if (block->size >= size) return ptr;
    
    void* new_ptr = malloc(size);
    if (!new_ptr) return NULL;
    
    memcpy(new_ptr, ptr, block->size);
    free(ptr);
    return new_ptr;
}

/* --- IPC & Graphics --- */

int shmget(int key, size_t size, int flags) {
    int64_t ret = syscall3(SYS_SHMGET, (uint64_t)key, (uint64_t)size, (uint64_t)flags);
    return (int)af_handle_syscall_ret("shmget", ret);
}

void* shmat(int shmid, void* addr, int flags) {
    int64_t ret = syscall3(SYS_SHMAT, (uint64_t)shmid, (uint64_t)addr, (uint64_t)flags);
    if (ret < 0) {
        af_handle_syscall_ret("shmat", ret);
        return NULL;
    }
    return (void*)ret;
}

int shmdt(const void* addr) {
    int64_t ret = syscall1(SYS_SHMDT, (uint64_t)addr);
    return (int)af_handle_syscall_ret("shmdt", ret);
}

int msg_send(uint32_t dest_pid, ipc_msg_t* msg) {
    if (!msg) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "msg_send");
        return -1;
    }
    int64_t ret = syscall2(SYS_MSG_SEND, (uint64_t)dest_pid, (uint64_t)msg);
    return (int)af_handle_syscall_ret("msg_send", ret);
}

int msg_recv(ipc_msg_t* msg, int block) {
    if (!msg) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "msg_recv");
        return -1;
    }
    int64_t ret = syscall2(SYS_MSG_RECV, (uint64_t)msg, (uint64_t)block);
    return (int)af_handle_syscall_ret("msg_recv", ret);
}

int get_pid_by_name(const char* name) {
    if (!name) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "get_pid_by_name");
        return -1;
    }
    int64_t ret = syscall1(SYS_GET_PID_BY_NAME, (uint64_t)name);
    return (int)af_handle_syscall_ret("get_pid_by_name", ret);
}

int fb_get_info(fb_info_t* info) {
    if (!info) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "fb_get_info");
        return -1;
    }
    int64_t ret = syscall1(SYS_FB_GET_INFO, (uint64_t)info);
    return (int)af_handle_syscall_ret("fb_get_info", ret);
}

void gfx_draw_pixel(surface_t* s, int x, int y, uint32_t color) {
    if (x < 0 || x >= (int)s->width || y < 0 || y >= (int)s->height) return;
    s->buffer[y * s->width + x] = color;
}

void gfx_fill_rect(surface_t* s, int x, int y, int w, int h, uint32_t color) {
    for (int i = y; i < y + h; i++) {
        for (int j = x; j < x + w; j++) {
            gfx_draw_pixel(s, j, i, color);
        }
    }
}

void gfx_draw_rect(surface_t* s, int x, int y, int w, int h, uint32_t color) {
    for (int j = x; j < x + w; j++) {
        gfx_draw_pixel(s, j, y, color);
        gfx_draw_pixel(s, j, y + h - 1, color);
    }
    for (int i = y; i < y + h; i++) {
        gfx_draw_pixel(s, x, i, color);
        gfx_draw_pixel(s, x + w - 1, i, color);
    }
}

static uint8_t font8x8_basic[128][8] = {
    ['A'] = {0x18, 0x3C, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00},
    ['B'] = {0x7C, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x7C, 0x00},
    ['C'] = {0x3C, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x00},
    ['D'] = {0x78, 0x6C, 0x66, 0x66, 0x66, 0x6C, 0x78, 0x00},
    ['E'] = {0x7E, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x7E, 0x00},
    ['F'] = {0x7E, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x60, 0x00},
    ['G'] = {0x3C, 0x66, 0x60, 0x6E, 0x66, 0x66, 0x3E, 0x00},
    ['H'] = {0x66, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00},
    ['I'] = {0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00},
    ['J'] = {0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0x6C, 0x38, 0x00},
    ['K'] = {0x66, 0x6C, 0x78, 0x70, 0x78, 0x6C, 0x66, 0x00},
    ['L'] = {0x60, 0x60, 0x60, 0x60, 0x60, 0x60, 0x7E, 0x00},
    ['M'] = {0x63, 0x77, 0x7F, 0x6B, 0x63, 0x63, 0x63, 0x00},
    ['N'] = {0x66, 0x76, 0x7E, 0x7E, 0x6E, 0x66, 0x66, 0x00},
    ['O'] = {0x3C, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00},
    ['P'] = {0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x00},
    ['Q'] = {0x3C, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x0E, 0x00},
    ['R'] = {0x7C, 0x66, 0x66, 0x7C, 0x78, 0x6C, 0x66, 0x00},
    ['S'] = {0x3C, 0x66, 0x30, 0x18, 0x0C, 0x66, 0x3C, 0x00},
    ['T'] = {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00},
    ['U'] = {0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00},
    ['V'] = {0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00},
    ['W'] = {0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63, 0x00},
    ['X'] = {0x66, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x66, 0x00},
    ['Y'] = {0x66, 0x66, 0x66, 0x3C, 0x18, 0x18, 0x18, 0x00},
    ['Z'] = {0x7E, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x7E, 0x00},
    ['a'] = {0x00, 0x00, 0x3C, 0x06, 0x3E, 0x66, 0x3E, 0x00},
    ['b'] = {0x60, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x7C, 0x00},
    ['c'] = {0x00, 0x00, 0x3C, 0x60, 0x60, 0x66, 0x3C, 0x00},
    ['d'] = {0x06, 0x06, 0x3E, 0x66, 0x66, 0x66, 0x3E, 0x00},
    ['e'] = {0x00, 0x00, 0x3C, 0x66, 0x7E, 0x60, 0x3C, 0x00},
    ['f'] = {0x1C, 0x36, 0x30, 0x78, 0x30, 0x30, 0x30, 0x00},
    ['g'] = {0x00, 0x00, 0x3E, 0x66, 0x66, 0x3E, 0x06, 0x3C},
    ['h'] = {0x60, 0x60, 0x7C, 0x66, 0x66, 0x66, 0x66, 0x00},
    ['i'] = {0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x3C, 0x00},
    ['j'] = {0x06, 0x00, 0x06, 0x06, 0x06, 0x66, 0x3C, 0x00},
    ['k'] = {0x60, 0x60, 0x66, 0x6C, 0x78, 0x6C, 0x66, 0x00},
    ['l'] = {0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00},
    ['m'] = {0x00, 0x00, 0x6B, 0x7F, 0x6B, 0x63, 0x63, 0x00},
    ['n'] = {0x00, 0x00, 0x7C, 0x66, 0x66, 0x66, 0x66, 0x00},
    ['o'] = {0x00, 0x00, 0x3C, 0x66, 0x66, 0x66, 0x3C, 0x00},
    ['p'] = {0x00, 0x00, 0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60},
    ['q'] = {0x00, 0x00, 0x3E, 0x66, 0x66, 0x3E, 0x06, 0x06},
    ['r'] = {0x00, 0x00, 0x7C, 0x66, 0x60, 0x60, 0x60, 0x00},
    ['s'] = {0x00, 0x00, 0x3E, 0x60, 0x3C, 0x06, 0x7C, 0x00},
    ['t'] = {0x30, 0x30, 0x7C, 0x30, 0x30, 0x36, 0x1C, 0x00},
    ['u'] = {0x00, 0x00, 0x66, 0x66, 0x66, 0x66, 0x3E, 0x00},
    ['v'] = {0x00, 0x00, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00},
    ['w'] = {0x00, 0x00, 0x63, 0x63, 0x6B, 0x7F, 0x36, 0x00},
    ['x'] = {0x00, 0x00, 0x66, 0x3C, 0x18, 0x3C, 0x66, 0x00},
    ['y'] = {0x00, 0x00, 0x66, 0x66, 0x66, 0x3E, 0x06, 0x3C},
    ['z'] = {0x00, 0x00, 0x7E, 0x0C, 0x18, 0x30, 0x7E, 0x00},
    ['0'] = {0x3C, 0x66, 0x6E, 0x76, 0x66, 0x66, 0x3C, 0x00},
    ['1'] = {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00},
    ['2'] = {0x3C, 0x66, 0x06, 0x0C, 0x18, 0x30, 0x7E, 0x00},
    ['3'] = {0x3E, 0x06, 0x06, 0x1C, 0x06, 0x06, 0x3E, 0x00},
    ['4'] = {0x06, 0x0E, 0x1E, 0x36, 0x7E, 0x06, 0x06, 0x00},
    ['5'] = {0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00},
    ['6'] = {0x1C, 0x30, 0x60, 0x7C, 0x66, 0x66, 0x3C, 0x00},
    ['7'] = {0x7E, 0x06, 0x0C, 0x18, 0x18, 0x18, 0x18, 0x00},
    ['8'] = {0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00},
    ['9'] = {0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00},
    [':'] = {0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00},
    ['.'] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00},
    [' '] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    ['-'] = {0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00},
    ['('] = {0x0C, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0C, 0x00},
    [')'] = {0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00},
};

void gfx_draw_char(surface_t* s, int x, int y, char c, uint32_t color) {
    if ((unsigned char)c >= 128) return;
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            if (font8x8_basic[(int)c][i] & (1 << (7 - j))) {
                gfx_draw_pixel(s, x + j, y + i, color);
            }
        }
    }
}

void gfx_draw_string(surface_t* s, int x, int y, const char* str, uint32_t color) {
    while (*str) {
        gfx_draw_char(s, x, y, *str, color);
        x += 8;
        str++;
    }
}

/* --- TTY --- */

int ioctl(int fd, uint32_t cmd, void* arg) {
    int64_t ret = syscall3(SYS_IOCTL, (uint64_t)fd, (uint64_t)cmd, (uint64_t)arg);
    return (int)af_handle_syscall_ret("ioctl", ret);
}

int tcgetattr(int fd, struct termios* term) {
    if (!term) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "tcgetattr");
        return -1;
    }
    return ioctl(fd, TCGETS, term);
}

int tcsetattr(int fd, int optional_actions, const struct termios* term) {
    if (!term) {
        af_set_errno(AF_ERR_INVAL);
        af_log_write_raw("userland invalid arg in ", "tcsetattr");
        return -1;
    }
    (void)optional_actions;
    return ioctl(fd, TCSETS, (void*)term);
}

void af_log_error(const char* format, ...) {
    char msg[256];
    va_list ap;
    va_start(ap, format);
    vsnprintf(msg, sizeof(msg), format, ap);
    va_end(ap);
    af_log_write_raw("[ERR] ", msg);
}

void af_log_info(const char* format, ...) {
    char msg[256];
    va_list ap;
    va_start(ap, format);
    vsnprintf(msg, sizeof(msg), format, ap);
    va_end(ap);
    af_log_write_raw("[INFO] ", msg);
}

/* --- Formatted Output --- */

static void itoa(char* buf, int64_t n, int base) {
    static char digits[] = "0123456789abcdef";
    char* p = buf;
    int64_t sign = n;
    
    if (sign < 0 && base == 10) n = -n;
    
    do {
        *p++ = digits[n % base];
    } while ((n /= base) > 0);
    
    if (sign < 0 && base == 10) *p++ = '-';
    *p = '\0';
    
    // Reverse
    char* start = buf;
    char* end = p - 1;
    while (start < end) {
        char tmp = *start;
        *start++ = *end;
        *end-- = tmp;
    }
}

static void uitoa(char* buf, uint64_t n, int base) {
    static char digits[] = "0123456789abcdef";
    char* p = buf;
    
    do {
        *p++ = digits[n % base];
    } while ((n /= base) > 0);
    
    *p = '\0';
    
    // Reverse
    char* start = buf;
    char* end = p - 1;
    while (start < end) {
        char tmp = *start;
        *start++ = *end;
        *end-- = tmp;
    }
}

int vsnprintf(char* str, size_t size, const char* format, va_list ap) {
    size_t written = 0;
    const char* f = format;
    char* s = str;
    
    while (*f && written < size - 1) {
        if (*f == '%') {
            f++;
            if (*f == 's') {
                const char* val = va_arg(ap, const char*);
                while (*val && written < size - 1) {
                    *s++ = *val++;
                    written++;
                }
            } else if (*f == 'd') {
                int64_t val = va_arg(ap, int64_t);
                char buf[32];
                itoa(buf, val, 10);
                char* p = buf;
                while (*p && written < size - 1) {
                    *s++ = *p++;
                    written++;
                }
            } else if (*f == 'u') {
                uint64_t val = va_arg(ap, uint64_t);
                char buf[32];
                uitoa(buf, val, 10);
                char* p = buf;
                while (*p && written < size - 1) {
                    *s++ = *p++;
                    written++;
                }
            } else if (*f == 'x' || *f == 'p') {
                uint64_t val = va_arg(ap, uint64_t);
                char buf[32];
                uitoa(buf, val, 16);
                char* p = buf;
                while (*p && written < size - 1) {
                    *s++ = *p++;
                    written++;
                }
            } else if (*f == '%') {
                *s++ = '%';
                written++;
            }
        } else {
            *s++ = *f;
            written++;
        }
        f++;
    }
    
    *s = '\0';
    return written;
}

int snprintf(char* str, size_t size, const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(str, size, format, ap);
    va_end(ap);
    return ret;
}

int printf(const char* format, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, format);
    int ret = vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    print(buf);
    return ret;
}

/* --- Entry Point --- */

void _start(void) {
    // According to System V ABI for x86-64:
    // [rsp] is argc
    // [rsp + 8] is argv[0]
    // ...
    // Since we are in a C function, we use a bit of assembly to get them.
    int argc;
    char** argv;

    __asm__ volatile (
        "mov 0(%%rbp), %%rdi\n"   // argc is at [rbp] if prologue was pushed, but wait...
        "lea 8(%%rbp), %%rsi\n"   // argv starts after argc
        : "=D"(argc), "=S"(argv)
    );
    
    // Actually, a safer way without assuming prologue:
    __asm__ volatile (
        "mov (%%rsp), %%rdi\n"
        "lea 8(%%rsp), %%rsi\n"
        "andq $-16, %%rsp\n" // Align stack for calls
        "call main\n"
        "mov %%rax, %%rdi\n"
        "call exit\n"
        ::: "rdi", "rsi", "rax"
    );
    
    while(1); // Should not reach here
}

// Dummy __main for MinGW
void __main(void) {}
