#include "comd.h"

static char cwd[256];

static const char *const logo_art[] = {
    "                           ..........................\n",
    "                        :+#%%%%%%%%%%%%%%%%%%%%%%%%%##+:\n",
    "                      :#@@@@%%%%%%%%%%%%%%%%%%%%%%%%@@@@*.\n",
    "                     :%@%###############################%%.\n",
    "                     *@%#------------------------------*%@+\n",
    "                     #%%#----------------------------=#%%@+\n",
    "                     *%%#---------------------------+%%%%@+\n",
    "                     *%%%###########################%%%%%@+\n",
    "                     *%%%%%%%%%%%%%%%%%%%%%%%%%@%%%%%#%%%@+\n",
    "                     *%%%%%%%%%%%%%%=-------*%@*:::::*%%%@+\n",
    "                     *%%%%%%%%%%%%%+-------+%%#:::.-#%%%%@+\n",
    "                     *%%%%%%%%%%%%*-------=%@%-:::+%%%%%%@+\n",
    "                     *%%%%%%%%%%%%--------#@%-::-*%%%%%%%@+\n",
    "                     *%%%%%%%%%%%=-------+@%=.:=%%%%%%%%%@+\n",
    "                     *%%%%%%%%%%*-------=%%=.:*%%%%%%%%%%@+\n",
    "                     *@%%%%%%%%#--------#@+.=%@%%%%%%%%%%@+\n",
    "                     -@%%%%%%%%=-------*@*:*%%%%%%%%%%%%%%:\n",
    "                      =%@%%%%%%########%%##%%%%%%%%%%%%@%-\n",
    "                       .+#%%%%@@@@@@@@@%%@@%%%%%%%%%%%#=.\n",
    "                          .-=======================--.\n",
};

static void print_logo(void)
{
    for (size_t i = 0; i < sizeof(logo_art) / sizeof(logo_art[0]); i++)
        printf("%s", logo_art[i]);
}

static void append_str(char *dst, size_t cap, const char *s)
{
    size_t n = strlen(dst);

    while (*s && n + 1 < cap)
        dst[n++] = *s++;
    dst[n] = '\0';
}

static void normalize_path(const char *raw, char *out, size_t cap)
{
    size_t olen = 0;
    const char *p = raw;

    out[0] = '\0';
    while (*p) {
        const char *start;
        size_t len;

        while (*p == '/')
            p++;
        if (!*p)
            break;
        start = p;
        while (*p && *p != '/')
            p++;
        len = (size_t)(p - start);
        if (len == 1 && start[0] == '.')
            continue;
        if (len == 2 && start[0] == '.' && start[1] == '.') {
            while (olen > 0 && out[olen - 1] != '/')
                olen--;
            if (olen > 0)
                olen--;
            out[olen] = '\0';
            continue;
        }
        if (olen + 1 + len + 1 > cap)
            break;
        out[olen++] = '/';
        memcpy(out + olen, start, len);
        olen += len;
        out[olen] = '\0';
    }
    if (olen == 0) {
        out[0] = '/';
        out[1] = '\0';
    }
}

static void resolve_path(const char *arg, char *out, size_t cap)
{
    char raw[512];

    if (!arg || !arg[0])
        arg = ".";
    if (arg[0] == '/') {
        strcpy(raw, arg);
    } else {
        strcpy(raw, cwd);
        append_str(raw, sizeof(raw), "/");
        append_str(raw, sizeof(raw), arg);
    }
    normalize_path(raw, out, cap);
}

static void cmd_help(void)
{
    printf("Available commands:\n");
    printf("  help          show this help\n");
    printf("  ls [path]     list directory\n");
    printf("  cd [path]     change directory\n");
    printf("  pwd           print working directory\n");
    printf("  cat <file>    print file contents\n");
    printf("  echo <text>   print text\n");
    printf("  clear         clear screen\n");
    printf("  ver           show version\n");
    printf("  run <tapp>    run application\n");
    printf("  exit          exit shell\n");
}

static void cmd_ls(const char *arg)
{
    char path[512];
    string *list;

    resolve_path(arg[0] ? arg : ".", path, sizeof(path));
    list = sys_listdir(path);
    if (!list) {
        printf("ls: %s: not a directory\n", path);
        return;
    }
    for (int i = 0; list[i]; i++)
        printf("%s\n", list[i]);
}

static void cmd_cd(const char *arg)
{
    char path[512];
    string *list;

    resolve_path(arg[0] ? arg : "/", path, sizeof(path));
    list = sys_listdir(path);
    if (!list) {
        printf("cd: %s: no such directory\n", arg);
        return;
    }
    strcpy(cwd, path);
}

static void cmd_cat(const char *arg)
{
    char path[512];
    string data;
    size_t len;

    if (!arg[0]) {
        printf("usage: cat <file>\n");
        return;
    }
    resolve_path(arg, path, sizeof(path));
    data = sys_readfile(path);
    if (!data) {
        printf("cat: %s: no such file\n", path);
        return;
    }
    printf("%s", data);
    len = strlen(data);
    if (len == 0 || data[len - 1] != '\n')
        printf("\n");
}

static void run_path(const char *arg)
{
    char path[512];
    long r;

    if (!arg[0]) {
        printf("usage: run <tapp>\n");
        return;
    }
    resolve_path(arg, path, sizeof(path));
    r = sys_exec(path);
    if (r != 0)
        printf("comd: %s: cannot execute\n", path);
    else
        printf("\n");
}

int main(void)
{
    char line[256];

    cwd[0] = '/';
    cwd[1] = '\0';

    print_logo();
    printf("Transer Kernel OS Command Line Interface\n");
    printf("Type 'help' for commands.\n\n");

    for (;;) {
        char *p;
        char *cmd;
        char *arg;

        printf("TKC %s> ", cwd);
        if (sys_readline(line, sizeof(line)) < 0)
            continue;

        p = line;
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            continue;

        cmd = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (*p) {
            *p = '\0';
            p++;
        }
        while (*p == ' ' || *p == '\t')
            p++;
        arg = p;

        if (strcmp(cmd, "help") == 0) {
            cmd_help();
        } else if (strcmp(cmd, "ls") == 0) {
            cmd_ls(arg);
        } else if (strcmp(cmd, "cd") == 0) {
            cmd_cd(arg);
        } else if (strcmp(cmd, "pwd") == 0) {
            printf("%s\n", cwd);
        } else if (strcmp(cmd, "cat") == 0) {
            cmd_cat(arg);
        } else if (strcmp(cmd, "echo") == 0) {
            printf("%s\n", arg);
        } else if (strcmp(cmd, "clear") == 0) {
            sys_clear();
        } else if (strcmp(cmd, "ver") == 0) {
            printf("Transer Kernel OS 0.1 - comd shell\n");
        } else if (strcmp(cmd, "run") == 0) {
            run_path(arg);
        } else if (strcmp(cmd, "exit") == 0) {
            printf("bye\n");
            sys_exit(0);
        } else {
            char path[512];

            resolve_path(cmd, path, sizeof(path));
            if (sys_readfile(path)) {
                run_path(cmd);
            } else {
                printf("comd: %s: command not found\n", cmd);
            }
        }
    }
    return 0;
}
