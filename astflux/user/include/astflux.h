#ifndef ASTFLUX_USER_H
#define ASTFLUX_USER_H

#include <stdint.h>
#include <stddef.h>

#include <stdarg.h>

extern int af_errno;

#define AF_ERR_OK      0
#define AF_ERR_INVAL   1
#define AF_ERR_NOMEM   2
#define AF_ERR_IO      3
#define AF_ERR_UNKNOWN 255

void af_set_errno(int err);
int af_get_errno(void);
void af_enable_logging(int enable);
void af_log_error(const char* format, ...);
void af_log_info(const char* format, ...);

/* --- Signals --- */
#define SIGHUP    1
#define SIGINT    2
#define SIGQUIT   3
#define SIGILL    4
#define SIGTRAP   5
#define SIGABRT   6
#define SIGBUS    7
#define SIGFPE    8
#define SIGKILL   9
#define SIGUSR1   10
#define SIGSEGV   11
#define SIGUSR2   12
#define SIGPIPE   13
#define SIGALRM   14
#define SIGTERM   15
#define SIGCHLD   17
#define SIGCONT   18
#define SIGSTOP   19
#define SIGTSTP   20

typedef void (*sighandler_t)(int);
#define SIG_DFL ((sighandler_t)0)
#define SIG_IGN ((sighandler_t)1)
#define SIG_ERR ((sighandler_t)-1)

int kill(uint32_t pid, int sig);
sighandler_t signal(int sig, sighandler_t handler);
int set_foreground(uint32_t pid);

/* --- System Call Numbers --- */
#define SYS_WRITE 1
#define SYS_YIELD 2
#define SYS_EXIT  3
#define SYS_OPEN  4
#define SYS_READ  5
#define SYS_EXEC  6
#define SYS_CLOSE 7
#define SYS_CREATE 8
#define SYS_MKDIR 9
#define SYS_STAT 10
#define SYS_READDIR 11
#define SYS_WAIT  12
#define SYS_PIPE  13
#define SYS_KILL  14
#define SYS_SIGNAL 15
#define SYS_FORK  16
#define SYS_GET_TASKS 17
#define SYS_CLEAR_SCREEN 18
#define SYS_CHDIR 19
#define SYS_DUP2  20
#define SYS_FB_GET_INFO 21
#define SYS_SHMGET 22
#define SYS_SHMAT  23
#define SYS_SHMDT  24
#define SYS_SHMCTL 25
#define SYS_MSG_SEND 26
#define SYS_MSG_RECV 27
#define SYS_GET_PID_BY_NAME 28
#define SYS_GETCWD 29
#define SYS_BRK 30
#define SYS_SET_FOREGROUND 31
#define SYS_IOCTL 32
#define SYS_GETPID 33
#define SYS_GETPPID 34
#define SYS_MEM_INFO 35
#define SYS_SLEEP_MS 36

/* --- Types --- */
typedef struct {
    uint32_t id;
    uint32_t state;
    uint32_t parent_id;
    char name[32];
} task_info_t;

typedef struct {
    uint64_t total;
    uint64_t used;
    uint64_t free;
} mem_info_t;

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
} ipc_msg_t;

/* --- Syscall Wrappers --- */
int64_t syscall0(uint64_t n);
int64_t syscall1(uint64_t n, uint64_t a1);
int64_t syscall2(uint64_t n, uint64_t a1, uint64_t a2);
int64_t syscall3(uint64_t n, uint64_t a1, uint64_t a2, uint64_t a3);

/* --- Standard Library Functions --- */
void* memset(void* dest, int ch, size_t count);
void* memcpy(void* dest, const void* src, size_t count);
size_t strlen(const char* s);
int strcmp(const char* s1, const char* s2);
char* strcpy(char* dest, const char* src);
char* strncpy(char* dest, const char* src, size_t n);
char* strchr(const char* s, int c);
char* strrchr(const char* s, int c);

void print(const char* s);
int printf(const char* format, ...);
int snprintf(char* str, size_t size, const char* format, ...);
int vsnprintf(char* str, size_t size, const char* format, va_list ap);
void exit(int code);

uint32_t getpid(void);
uint32_t getppid(void);
int get_tasks(task_info_t* buf, int count);
int get_mem_info(mem_info_t* info);
int sleep_ms(uint64_t ms);

int main(int argc, char** argv);
int fork(void);
int exec(const char* path, char* const argv[]);
int wait(int pid, int* status);
int open(const char* path, int flags);
int read(int fd, void* buf, size_t count);
int write(int fd, const void* buf, size_t count);
int close(int fd);
int chdir(const char* path);
int getcwd(char* buf, size_t size);
int pipe(int fds[2]);
int dup2(int oldfd, int newfd);

/* --- Memory Management --- */
void* sbrk(intptr_t increment);
void* malloc(size_t size);
void* realloc(void* ptr, size_t size);
void free(void* ptr);

/* --- IPC & Graphics --- */
#define GFX_MSG_CREATE_WINDOW  0x1001
#define GFX_MSG_WINDOW_CREATED 0x1002
#define GFX_MSG_DESTROY_WINDOW 0x1003
#define GFX_MSG_REDRAW         0x1004
#define GFX_MSG_MOUSE_EVENT    0x1005
#define GFX_MSG_KEY_EVENT      0x1006

typedef struct {
    uint32_t* buffer;
    uint32_t width;
    uint32_t height;
} surface_t;

void gfx_draw_pixel(surface_t* s, int x, int y, uint32_t color);
void gfx_fill_rect(surface_t* s, int x, int y, int w, int h, uint32_t color);
void gfx_draw_rect(surface_t* s, int x, int y, int w, int h, uint32_t color);
void gfx_draw_char(surface_t* s, int x, int y, char c, uint32_t color);
void gfx_draw_string(surface_t* s, int x, int y, const char* str, uint32_t color);

int shmget(int key, size_t size, int flags);
void* shmat(int shmid, void* addr, int flags);
int shmdt(const void* addr);
int msg_send(uint32_t dest_pid, ipc_msg_t* msg);
int msg_recv(ipc_msg_t* msg, int block);
int get_pid_by_name(const char* name);
int fb_get_info(fb_info_t* info);

/* --- TTY --- */
#define TTY_ECHO     (1 << 0)
#define TTY_ICANON   (1 << 1)
#define TTY_ISIG     (1 << 2)

#define TCGETS      0x5401
#define TCSETS      0x5402

struct termios {
    uint32_t c_iflag;
    uint32_t c_oflag;
    uint32_t c_cflag;
    uint32_t c_lflag;
    uint8_t  c_cc[20];
};

int ioctl(int fd, uint32_t cmd, void* arg);
int tcgetattr(int fd, struct termios* term);
int tcsetattr(int fd, int optional_actions, const struct termios* term);

#endif
