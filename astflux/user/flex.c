#include "include/astflux.h"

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

struct cmd* execcmd(void) {
    struct execcmd* cmd = malloc(sizeof(*cmd));
    memset(cmd, 0, sizeof(*cmd));
    cmd->type = CMD_EXEC;
    return (struct cmd*)cmd;
}

struct cmd* redircmd(struct cmd* subcmd, char* file, int mode, int fd) {
    struct redircmd* cmd = malloc(sizeof(*cmd));
    memset(cmd, 0, sizeof(*cmd));
    cmd->type = CMD_REDIR;
    cmd->subcmd = subcmd;
    cmd->file = file;
    cmd->mode = mode;
    cmd->fd = fd;
    return (struct cmd*)cmd;
}

struct cmd* pipecmd(struct cmd* left, struct cmd* right) {
    struct pipecmd* cmd = malloc(sizeof(*cmd));
    memset(cmd, 0, sizeof(*cmd));
    cmd->type = CMD_PIPE;
    cmd->left = left;
    cmd->right = right;
    return (struct cmd*)cmd;
}

struct cmd* backcmd(struct cmd* subcmd) {
    struct backcmd* cmd = malloc(sizeof(*cmd));
    memset(cmd, 0, sizeof(*cmd));
    cmd->type = CMD_BACK;
    cmd->subcmd = subcmd;
    return (struct cmd*)cmd;
}

/* --- Разбор команд --- */

char whitespace[] = " \t\r\n\v";
char symbols[] = "<|>&()";

int gettoken(char** ps, char* es, char** q, char** eq) {
    char* s = *ps;
    int ret;

    while (s < es && strchr(whitespace, *s)) s++;
    if (q) *q = s;
    if (s == es) return 0;

    ret = *s;
    switch (*s) {
        case '|':
        case '<':
        case '>':
        case '&':
        case '(':
        case ')':
            s++;
            break;
        default:
            ret = 'a';
            while (s < es && !strchr(whitespace, *s) && !strchr(symbols, *s)) s++;
            break;
    }
    if (eq) *eq = s;

    while (s < es && strchr(whitespace, *s)) s++;
    *ps = s;
    return ret;
}

int peek(char** ps, char* es, char* toks) {
    char* s = *ps;
    while (s < es && strchr(whitespace, *s)) s++;
    *ps = s;
    return *s && strchr(toks, *s);
}

struct cmd* parsepipe(char**, char*);
struct cmd* parseexec(char**, char*);
struct cmd* parseredir(struct cmd*, char**, char*);

struct cmd* parseline(char** ps, char* es) {
    struct cmd* cmd = parsepipe(ps, es);
    while (peek(ps, es, "&")) {
        gettoken(ps, es, 0, 0);
        cmd = backcmd(cmd);
    }
    return cmd;
}

struct cmd* parsepipe(char** ps, char* es) {
    struct cmd* cmd = parseexec(ps, es);
    if (peek(ps, es, "|")) {
        gettoken(ps, es, 0, 0);
        cmd = pipecmd(cmd, parsepipe(ps, es));
    }
    return cmd;
}

struct cmd* parseredir(struct cmd* cmd, char** ps, char* es) {
    int tok;
    char* q, * eq;

    while (peek(ps, es, "<>")) {
        tok = gettoken(ps, es, 0, 0);
        if (gettoken(ps, es, &q, &eq) != 'a') {
            print("FLEX: missing file for redirection\n");
            return cmd;
        }
        switch (tok) {
            case '<':
                cmd = redircmd(cmd, q, 0, 0);
                break;
            case '>':
                cmd = redircmd(cmd, q, 1, 1);
                break;
        }
        *eq = 0;
    }
    return cmd;
}

struct cmd* parseexec(char** ps, char* es) {
    char* q, * eq;
    int tok, argc;
    struct execcmd* cmd;
    struct cmd* ret;

    ret = execcmd();
    cmd = (struct execcmd*)ret;

    argc = 0;
    ret = parseredir(ret, ps, es);
    while (!peek(ps, es, "|)&")) {
        if ((tok = gettoken(ps, es, &q, &eq)) == 0) break;
        if (tok != 'a') {
            printf("FLEX: syntax error\n");
            return ret;
        }
        cmd->argv[argc] = q;
        *eq = 0;
        argc++;
        if (argc >= MAXARGS) {
            printf("FLEX: too many arguments\n");
            break;
        }
        ret = parseredir(ret, ps, es);
    }
    cmd->argv[argc] = 0;
    return ret;
}

/* --- Исполнение команд --- */

void runcmd(struct cmd* cmd) {
    int p[2];
    struct execcmd* ecmd;
    struct pipecmd* pcmd;
    struct redircmd* rcmd;
    struct backcmd* bcmd;

    if (cmd == 0) exit(0);

    switch (cmd->type) {
        case CMD_EXEC:
            ecmd = (struct execcmd*)cmd;
            if (ecmd->argv[0] == 0) exit(0);
            
            // Восстанавливаем обработчик сигналов для дочернего процесса
            signal(SIGINT, SIG_DFL);
            
            exec(ecmd->argv[0], ecmd->argv);
            printf("FLEX: exec %s failed\n", ecmd->argv[0]);
            break;

        case CMD_REDIR:
            rcmd = (struct redircmd*)cmd;
            close(rcmd->fd);
            if (open(rcmd->file, rcmd->mode) < 0) {
                printf("FLEX: open %s failed\n", rcmd->file);
                exit(1);
            }
            runcmd(rcmd->subcmd);
            break;

        case CMD_PIPE:
            pcmd = (struct pipecmd*)cmd;
            if (pipe(p) < 0) {
                printf("FLEX: pipe failed\n");
                exit(1);
            }
            if (fork() == 0) {
                close(1);
                dup2(p[1], 1);
                close(p[0]);
                close(p[1]);
                runcmd(pcmd->left);
            }
            if (fork() == 0) {
                close(0);
                dup2(p[0], 0);
                close(p[0]);
                close(p[1]);
                runcmd(pcmd->right);
            }
            close(p[0]);
            close(p[1]);
            wait(-1, 0);
            wait(-1, 0);
            break;

        case CMD_BACK:
            bcmd = (struct backcmd*)cmd;
            if (fork() == 0)
                runcmd(bcmd->subcmd);
            break;
    }
    exit(0);
}

/* --- Главный цикл --- */

#define MAX_HISTORY 16
static char history[MAX_HISTORY][MAX_CMD_LEN];
static int history_count = 0;
static int history_index = 0;

static void add_to_history(const char* cmd) {
    if (cmd[0] == '\0') return;
    
    // Don't add if same as last
    if (history_count > 0) {
        int last = (history_index + MAX_HISTORY - 1) % MAX_HISTORY;
        if (strcmp(history[last], cmd) == 0) return;
    }

    strcpy(history[history_index], cmd);
    history_index = (history_index + 1) % MAX_HISTORY;
    if (history_count < MAX_HISTORY) history_count++;
}

static int readline(char* buf, size_t size) {
    struct termios old_term, new_term;
    if (tcgetattr(0, &old_term) < 0) return -1;
    new_term = old_term;
    new_term.c_lflag &= ~(TTY_ICANON | TTY_ECHO);
    tcsetattr(0, 0, &new_term);

    int pos = 0;
    int history_nav_idx = history_count; 

    while (pos < (int)size - 1) {
        char c;
        if (read(0, &c, 1) <= 0) break;

        if (c == '\n' || c == '\r') {
            buf[pos] = 0;
            printf("\n");
            break;
        } else if (c == 0x08 || c == 0x7f) { // Backspace
            if (pos > 0) {
                pos--;
                printf("\b \b");
            }
        } else if (c == 27) { // Escape sequence
            char seq[2];
            if (read(0, &seq[0], 1) > 0 && read(0, &seq[1], 1) > 0) {
                if (seq[0] == '[') {
                    if (seq[1] == 'A') { // Up arrow
                        if (history_count > 0 && history_nav_idx > 0) {
                            history_nav_idx--;
                            // Clear current line
                            while (pos > 0) {
                                printf("\b \b");
                                pos--;
                            }
                            // Calculate history entry index
                            int idx = (history_index - history_count + history_nav_idx + MAX_HISTORY) % MAX_HISTORY;
                            strcpy(buf, history[idx]);
                            pos = strlen(buf);
                            printf("%s", buf);
                        }
                    } else if (seq[1] == 'B') { // Down arrow
                        if (history_nav_idx < history_count) {
                            history_nav_idx++;
                            // Clear current line
                            while (pos > 0) {
                                printf("\b \b");
                                pos--;
                            }
                            if (history_nav_idx < history_count) {
                                int idx = (history_index - history_count + history_nav_idx + MAX_HISTORY) % MAX_HISTORY;
                                strcpy(buf, history[idx]);
                                pos = strlen(buf);
                                printf("%s", buf);
                            } else {
                                buf[0] = 0;
                                pos = 0;
                            }
                        }
                    }
                }
            }
        } else if (c >= 32 && c <= 126) {
            buf[pos++] = c;
            char out[2] = {c, 0};
            printf("%s", out);
        }
    }

    tcsetattr(0, 0, &old_term);
    return pos;
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    static char buf[MAX_CMD_LEN];
    char cwd[64];
    uint32_t shell_pid = getpid();

    print("Welcome to FLEX Shell for AstraFlux OS (cit_quantum)!\n");
    
    // Игнорируем Ctrl+C в самой оболочке
    signal(SIGINT, SIG_IGN);

    while (1) {
        getcwd(cwd, sizeof(cwd));
        printf("flex:%s> ", cwd);

        memset(buf, 0, sizeof(buf));
        if (readline(buf, sizeof(buf)) < 0) {
            // Fallback to simple read if ioctl fails
            int n = read(0, (uint8_t*)buf, sizeof(buf));
            if (n <= 0) continue;
            buf[n - 1] = 0;
        }

        if (strcmp(buf, "exit") == 0) break;
        if (strcmp(buf, "help") == 0) {
            printf("FLEX Shell v0.2\n");
            printf("Built-in commands: cd, exit, help, history, sleep\n");
            continue;
        }
        if (strcmp(buf, "history") == 0) {
            for (int i = 0; i < history_count; i++) {
                int idx = (history_index - history_count + i + MAX_HISTORY) % MAX_HISTORY;
                printf("%d: %s\n", i + 1, history[idx]);
            }
            continue;
        }
        if (buf[0] == 's' && buf[1] == 'l' && buf[2] == 'e' && buf[3] == 'e' && buf[4] == 'p' && (buf[5] == ' ' || buf[5] == '\0')) {
            if (buf[5] == '\0' || buf[6] == '\0') {
                printf("sleep: missing milliseconds argument\n");
            } else {
                char* arg = buf + 6;
                uint64_t ms = 0;
                while (*arg >= '0' && *arg <= '9') {
                    ms = ms * 10 + (uint64_t)(*arg - '0');
                    arg++;
                }
                if (ms == 0) {
                    printf("sleep: invalid value\n");
                } else {
                    sleep_ms(ms);
                }
            }
            continue;
        }
        
        add_to_history(buf);

        if (buf[0] == 'c' && buf[1] == 'd' && (buf[2] == ' ' || buf[2] == '\0')) {
            if (buf[2] == '\0' || buf[3] == '\0') {
                printf("cd: missing argument\n");
            } else if (chdir(buf + 3) < 0) {
                printf("cd: %s: no such directory\n", buf + 3);
            }
            continue;
        }

        int pid = fork();
        if (pid == 0) {
            runcmd(parseline((char**)&buf, buf + strlen(buf)));
        } else if (pid > 0) {
            // Устанавливаем дочерний процесс как фоновый для TTY
            set_foreground(pid);
            
            int status;
            wait(pid, &status);
            
            // После завершения процесса возвращаем фокус оболочке
            set_foreground(shell_pid);
        }
    }

    return 0;
}
