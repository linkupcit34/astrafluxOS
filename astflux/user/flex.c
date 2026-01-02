#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* --- Системные вызовы AstraFlux --- */

#define SYS_WRITE 1
#define SYS_EXIT  3
#define SYS_OPEN  4
#define SYS_READ  5
#define SYS_EXEC  6
#define SYS_CLOSE 7
#define SYS_WAIT  12
#define SYS_PIPE  13
#define SYS_FORK  16
#define SYS_CHDIR 19
#define SYS_DUP2  20

static inline int64_t syscall3(uint64_t n, uint64_t a1, uint64_t a2, uint64_t a3) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n), "D"(a1), "S"(a2), "d"(a3) : "rcx", "r11", "memory");
    return ret;
}

static inline int64_t syscall2(uint64_t n, uint64_t a1, uint64_t a2) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n), "D"(a1), "S"(a2) : "rcx", "r11", "memory");
    return ret;
}

static inline int64_t syscall1(uint64_t n, uint64_t a1) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n), "D"(a1) : "rcx", "r11", "memory");
    return ret;
}

static inline int64_t syscall0(uint64_t n) {
    int64_t ret;
    __asm__ volatile("syscall" : "=a"(ret) : "a"(n) : "rcx", "r11", "memory");
    return ret;
}

/* --- Вспомогательные функции --- */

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

void print(const char* s) {
    syscall3(SYS_WRITE, 1, (uint64_t)s, strlen(s));
}

/* --- Парсер FLEX --- */

#define MAXARGS 16
#define MAX_CMD_LEN 128

typedef enum { CMD_EXEC, CMD_PIPE, CMD_REDIR, CMD_BACK } cmd_type_t;

struct cmd {
    cmd_type_t type;
};

struct execcmd {
    cmd_type_t type;
    char* argv[MAXARGS];
};

struct redircmd {
    cmd_type_t type;
    struct cmd* subcmd;
    char* file;
    int mode;
    int fd;
};

struct pipecmd {
    cmd_type_t type;
    struct cmd* left;
    struct cmd* right;
};

struct backcmd {
    cmd_type_t type;
    struct cmd* subcmd;
};

// Пул памяти для AST (упрощенно для Shell)
static uint8_t ast_pool[4096];
static size_t ast_offset = 0;

void* alloc_cmd(size_t size) {
    void* p = &ast_pool[ast_offset];
    ast_offset += size;
    memset(p, 0, size);
    return p;
}

struct cmd* execcmd(void) {
    struct execcmd* c = alloc_cmd(sizeof(*c));
    c->type = CMD_EXEC;
    return (struct cmd*)c;
}

struct cmd* redircmd(struct cmd* sub, char* file, int mode, int fd) {
    struct redircmd* c = alloc_cmd(sizeof(*c));
    c->type = CMD_REDIR;
    c->subcmd = sub;
    c->file = file;
    c->mode = mode;
    c->fd = fd;
    return (struct cmd*)c;
}

struct cmd* pipecmd(struct cmd* left, struct cmd* right) {
    struct pipecmd* c = alloc_cmd(sizeof(*c));
    c->type = CMD_PIPE;
    c->left = left;
    c->right = right;
    return (struct cmd*)c;
}

struct cmd* backcmd(struct cmd* sub) {
    struct backcmd* c = alloc_cmd(sizeof(*c));
    c->type = CMD_BACK;
    c->subcmd = sub;
    return (struct cmd*)c;
}

/* --- Разбор строки --- */

char symbols[] = "<|>&";

int gettoken(char** ps, char* es, char** q, char** eq) {
    char* s = *ps;
    while (s < es && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) s++;
    if (q) *q = s;
    int ret = 0;
    if (s == es) return 0;

    char* sym = symbols;
    bool is_sym = false;
    while (*sym) {
        if (*s == *sym) {
            is_sym = true;
            break;
        }
        sym++;
    }

    if (is_sym) {
        ret = *s;
        s++;
    } else {
        ret = 'a';
        while (s < es && !(*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) {
            bool inner_sym = false;
            char* inner_p = symbols;
            while (*inner_p) {
                if (*s == *inner_p) { inner_sym = true; break; }
                inner_p++;
            }
            if (inner_sym) break;
            s++;
        }
    }
    if (eq) *eq = s;
    while (s < es && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) s++;
    *ps = s;
    return ret;
}

struct cmd* parseexec(char** ps, char* es);

struct cmd* parseredir(struct cmd* c, char** ps, char* es) {
    int tok;
    char* q, *eq;
    while (gettoken(ps, es, &q, &eq) != 0) {
        tok = *(q);
        if (tok == '<' || tok == '>') {
            if (gettoken(ps, es, &q, &eq) != 'a') {
                print("Error: missing file for redirection\n");
                return c;
            }
            *eq = 0;
            if (tok == '<') c = redircmd(c, q, 0, 0); // O_RDONLY
            else c = redircmd(c, q, 1, 1); // O_WRONLY
        } else {
            *ps = q; // Назад, если не редирект
            break;
        }
    }
    return c;
}

struct cmd* parsepipe(char** ps, char* es) {
    struct cmd* c = parseexec(ps, es);
    if (gettoken(ps, es, 0, 0) == '|') {
        c = pipecmd(c, parsepipe(ps, es));
    } else {
        // Если не пайп, нужно вернуть указатель назад, но наш gettoken уже сдвинул его.
        // Для простоты в этом Shell мы просто ищем '|'
    }
    return c;
}

struct cmd* parseexec(char** ps, char* es) {
    struct execcmd* c = (struct execcmd*)execcmd();
    int argc = 0;
    char* q, *eq;
    
    while (argc < MAXARGS) {
        int tok = gettoken(ps, es, &q, &eq);
        if (tok == 0) break;
        if (tok != 'a') {
            *ps = q; // Вернуть символ парсеру выше
            break;
        }
        *eq = 0;
        c->argv[argc++] = q;
    }
    return (struct cmd*)c;
}

/* --- Исполнение --- */

void runcmd(struct cmd* c) {
    if (!c) syscall0(SYS_EXIT);

    switch (c->type) {
        case CMD_EXEC: {
            struct execcmd* ec = (struct execcmd*)c;
            if (ec->argv[0] == 0) syscall0(SYS_EXIT);
            syscall2(SYS_EXEC, (uint64_t)ec->argv[0], (uint64_t)ec->argv);
            print("Exec failed\n");
            break;
        }
        case CMD_PIPE: {
            struct pipecmd* pc = (struct pipecmd*)c;
            int p[2];
            syscall1(SYS_PIPE, (uint64_t)p);
            if (syscall0(SYS_FORK) == 0) {
                syscall2(SYS_DUP2, p[1], 1);
                syscall1(SYS_CLOSE, p[0]);
                syscall1(SYS_CLOSE, p[1]);
                runcmd(pc->left);
            }
            if (syscall0(SYS_FORK) == 0) {
                syscall2(SYS_DUP2, p[0], 0);
                syscall1(SYS_CLOSE, p[0]);
                syscall1(SYS_CLOSE, p[1]);
                runcmd(pc->right);
            }
            syscall1(SYS_CLOSE, p[0]);
            syscall1(SYS_CLOSE, p[1]);
            syscall2(SYS_WAIT, -1, 0);
            syscall2(SYS_WAIT, -1, 0);
            break;
        }
        case CMD_REDIR: {
            struct redircmd* rc = (struct redircmd*)c;
            syscall1(SYS_CLOSE, rc->fd);
            if (syscall2(SYS_OPEN, (uint64_t)rc->file, rc->mode) < 0) {
                print("Open failed\n");
                syscall0(SYS_EXIT);
            }
            runcmd(rc->subcmd);
            break;
        }
        case CMD_BACK: {
            struct backcmd* bc = (struct backcmd*)c;
            if (syscall0(SYS_FORK) == 0) {
                runcmd(bc->subcmd);
            }
            break;
        }
    }
    syscall0(SYS_EXIT);
}

int main() {
    static char buf[MAX_CMD_LEN];
    print("FLEX Shell v1.1\n");

    while (1) {
        print("FLEX> ");
        ast_offset = 0; // Сброс пула памяти
        memset(buf, 0, sizeof(buf));
        
        int n = syscall3(SYS_READ, 0, (uint64_t)buf, sizeof(buf) - 1);
        if (n <= 0) continue;
        buf[n] = 0;

        // Встроенные команды
        if (buf[0] == 'c' && buf[1] == 'd' && buf[2] == ' ') {
            buf[n-1] = 0; // Убрать \n
            if (syscall1(SYS_CHDIR, (uint64_t)buf + 3) < 0) {
                print("cd failed\n");
            }
            continue;
        }
        if (strcmp(buf, "exit\n") == 0) break;

        if (syscall0(SYS_FORK) == 0) {
            char* s = buf;
            char* es = buf + n;
            struct cmd* c = parseexec(&s, es);
            // Простая проверка на пайп после exec
            s = buf;
            while(s < es) {
                if(*s == '|') {
                    s = buf;
                    c = parsepipe(&s, es);
                    break;
                }
                s++;
            }
            runcmd(c);
        }
        syscall2(SYS_WAIT, -1, 0);
    }
    return 0;
}

// Точка входа для ELF
void _start() {
    main();
    syscall0(SYS_EXIT);
}
