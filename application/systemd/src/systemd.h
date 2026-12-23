#ifndef SYSTEMD_H
#define SYSTEMD_H

#include <stddef.h>
#include <stdint.h>

typedef char *string;

#define LISTDIST 1
#define READFILE 2
#define EXEC     3
#define WRITE    4
#define EXIT     5

void *syscall(int num, ...);
string *json_analysis(string manifest);
void exec_list(string cmd);
int printf(const char *fmt, ...);
int strcmp(const char *a, const char *b);
void *malloc(size_t n);
void free(void *p);

#endif
