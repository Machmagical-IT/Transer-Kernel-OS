#include "comd.h"
#include <stdarg.h>

void *memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;

    while (n--)
        *d++ = *s++;
    return dst;
}

void *memset(void *dst, int c, size_t n)
{
    unsigned char *d = dst;

    while (n--)
        *d++ = (unsigned char)c;
    return dst;
}

size_t strlen(const char *s)
{
    size_t n = 0;

    while (s[n])
        n++;
    return n;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

char *strcpy(char *dst, const char *src)
{
    char *d = dst;

    while ((*d++ = *src++))
        ;
    return dst;
}

static long raw_syscall(long num, long a1, long a2, long a3)
{
    register long rax __asm__("rax") = num;
    register long rdi __asm__("rdi") = a1;
    register long rsi __asm__("rsi") = a2;
    register long rdx __asm__("rdx") = a3;

    __asm__ volatile("int $0x80"
                     : "+a"(rax)
                     : "D"(rdi), "S"(rsi), "d"(rdx)
                     : "memory");
    return rax;
}

string *sys_listdir(const char *path)
{
    return (string *)(uintptr_t)raw_syscall(SYS_LISTDIR,
                                            (long)(uintptr_t)path, 0, 0);
}

string sys_readfile(const char *path)
{
    return (string)(uintptr_t)raw_syscall(SYS_READFILE,
                                          (long)(uintptr_t)path, 0, 0);
}

long sys_exec(const char *path)
{
    return raw_syscall(SYS_EXEC, (long)(uintptr_t)path, 0, 0);
}

long sys_write(const char *buf, size_t len)
{
    return raw_syscall(SYS_WRITE, (long)(uintptr_t)buf, (long)len, 0);
}

long sys_readline(char *buf, size_t cap)
{
    return raw_syscall(SYS_READLINE, (long)(uintptr_t)buf, (long)cap, 0);
}

long sys_clear(void)
{
    return raw_syscall(SYS_CLEAR, 0, 0, 0);
}

void sys_exit(int code)
{
    raw_syscall(SYS_EXIT, (long)code, 0, 0);
    for (;;)
        ;
}

static void buf_putc(char *buf, size_t cap, size_t *len, char c)
{
    if (*len + 1 < cap)
        buf[*len] = c;
    (*len)++;
}

static void buf_puts(char *buf, size_t cap, size_t *len, const char *s)
{
    while (*s)
        buf_putc(buf, cap, len, *s++);
}

static void buf_put_uint(char *buf, size_t cap, size_t *len,
                         unsigned long value, unsigned base, int upper)
{
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[32];
    size_t n = 0;

    if (value == 0) {
        tmp[n++] = '0';
    } else {
        while (value) {
            tmp[n++] = digits[value % base];
            value /= base;
        }
    }
    while (n--)
        buf_putc(buf, cap, len, tmp[n]);
}

int printf(const char *fmt, ...)
{
    char buf[512];
    size_t len = 0;
    va_list ap;

    va_start(ap, fmt);
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') {
            buf_putc(buf, sizeof(buf), &len, *p);
            continue;
        }
        p++;
        if (!*p)
            break;
        switch (*p) {
        case '%':
            buf_putc(buf, sizeof(buf), &len, '%');
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s)
                s = "(null)";
            buf_puts(buf, sizeof(buf), &len, s);
            break;
        }
        case 'd': {
            int v = va_arg(ap, int);
            if (v < 0) {
                buf_putc(buf, sizeof(buf), &len, '-');
                buf_put_uint(buf, sizeof(buf), &len,
                             (unsigned long)(-(long)v), 10, 0);
            } else {
                buf_put_uint(buf, sizeof(buf), &len,
                             (unsigned long)v, 10, 0);
            }
            break;
        }
        case 'u':
            buf_put_uint(buf, sizeof(buf), &len,
                         va_arg(ap, unsigned int), 10, 0);
            break;
        case 'x':
            buf_put_uint(buf, sizeof(buf), &len,
                         va_arg(ap, unsigned int), 16, 0);
            break;
        case 'c':
            buf_putc(buf, sizeof(buf), &len,
                     (char)va_arg(ap, int));
            break;
        default:
            buf_putc(buf, sizeof(buf), &len, '%');
            buf_putc(buf, sizeof(buf), &len, *p);
            break;
        }
    }
    va_end(ap);

    if (len > sizeof(buf) - 1)
        len = sizeof(buf) - 1;
    sys_write(buf, len);
    return (int)len;
}
