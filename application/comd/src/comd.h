#ifndef COMD_H
#define COMD_H

#include <stddef.h>
#include <stdint.h>

typedef char *string;

#define SYS_LISTDIST 1
#define SYS_READFILE 2
#define SYS_EXEC     3
#define SYS_WRITE    4
#define SYS_EXIT     5
#define SYS_READLINE 6
#define SYS_LISTDIR  7
#define SYS_CLEAR    8

string *sys_listdir(const char *path);
string sys_readfile(const char *path);
long sys_exec(const char *path);
long sys_write(const char *buf, size_t len);
long sys_readline(char *buf, size_t cap);
long sys_clear(void);
void sys_exit(int code) __attribute__((noreturn));

int printf(const char *fmt, ...);
void *memcpy(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strcpy(char *dst, const char *src);

#endif
