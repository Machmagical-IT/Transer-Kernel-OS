#include "systemd.h"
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

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;

    if (d < s) {
        while (n--)
            *d++ = *s++;
    } else {
        d += n;
        s += n;
        while (n--)
            *--d = *--s;
    }
    return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *pa = a;
    const unsigned char *pb = b;

    while (n--) {
        if (*pa != *pb)
            return (int)*pa - (int)*pb;
        pa++;
        pb++;
    }
    return 0;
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

#define HEAP_SIZE (64 * 1024)

typedef struct __attribute__((aligned(16))) heap_block {
    size_t size;
    struct heap_block *next;
    int free;
} heap_block_t;

static unsigned char heap[HEAP_SIZE] __attribute__((aligned(16)));
static heap_block_t *heap_head;

static void heap_init(void)
{
    heap_head = (heap_block_t *)heap;
    heap_head->size = HEAP_SIZE - sizeof(heap_block_t);
    heap_head->next = NULL;
    heap_head->free = 1;
}

void *malloc(size_t n)
{
    if (!heap_head)
        heap_init();
    if (n == 0)
        n = 1;
    n = (n + 15) & ~(size_t)15;

    for (heap_block_t *b = heap_head; b; b = b->next) {
        if (!b->free || b->size < n)
            continue;
        if (b->size >= n + sizeof(heap_block_t) + 16) {
            heap_block_t *nb =
                (heap_block_t *)((unsigned char *)(b + 1) + n);
            nb->size = b->size - n - sizeof(heap_block_t);
            nb->next = b->next;
            nb->free = 1;
            b->size = n;
            b->next = nb;
        }
        b->free = 0;
        return (void *)(b + 1);
    }
    return NULL;
}

void free(void *p)
{
    if (!p)
        return;
    if ((unsigned char *)p < heap || (unsigned char *)p >= heap + HEAP_SIZE)
        return;

    heap_block_t *b = ((heap_block_t *)p) - 1;
    b->free = 1;

    while (b->next && b->next->free) {
        b->size += sizeof(heap_block_t) + b->next->size;
        b->next = b->next->next;
    }
    for (heap_block_t *cur = heap_head; cur; cur = cur->next) {
        if (cur->next == b && cur->free) {
            cur->size += sizeof(heap_block_t) + b->size;
            cur->next = b->next;
            b = cur;
        }
    }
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

void *syscall(int num, ...)
{
    long a1 = 0;
    long a2 = 0;
    va_list ap;

    va_start(ap, num);
    switch (num) {
    case READFILE:
    case EXEC:
        a1 = (long)(uintptr_t)va_arg(ap, char *);
        break;
    case WRITE:
        a1 = (long)(uintptr_t)va_arg(ap, char *);
        a2 = va_arg(ap, long);
        break;
    case EXIT:
        a1 = va_arg(ap, long);
        break;
    default:
        break;
    }
    va_end(ap);

    return (void *)(uintptr_t)raw_syscall(num, a1, a2, 0);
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
    buf[len] = '\0';
    syscall(WRITE, buf, (long)len);
    return (int)len;
}

static void skip_ws(const char **pp)
{
    while (**pp == ' ' || **pp == '\n' || **pp == '\r' || **pp == '\t')
        (*pp)++;
}

static char *parse_string(const char **pp)
{
    size_t cap = 32;
    size_t len = 0;
    char *out;

    if (**pp != '"')
        return NULL;
    (*pp)++;
    out = malloc(cap);
    if (!out)
        return NULL;

    while (**pp && **pp != '"') {
        char c = *(*pp)++;

        if (c == '\\') {
            char e = *(*pp)++;
            switch (e) {
            case '"':  c = '"';  break;
            case '\\': c = '\\'; break;
            case '/':  c = '/';  break;
            case 'n':  c = '\n'; break;
            case 'r':  c = '\r'; break;
            case 't':  c = '\t'; break;
            case 'b':  c = '\b'; break;
            case 'f':  c = '\f'; break;
            default:   c = e;    break;
            }
        }
        if (len + 1 >= cap) {
            char *n = malloc(cap * 2);
            if (!n) {
                free(out);
                return NULL;
            }
            memcpy(n, out, len);
            free(out);
            out = n;
            cap *= 2;
        }
        out[len++] = c;
    }
    if (**pp != '"') {
        free(out);
        return NULL;
    }
    (*pp)++;
    out[len] = '\0';
    return out;
}

string *json_analysis(string manifest)
{
    const char *p;
    size_t cap = 8;
    size_t n = 0;
    string *arr;

    if (!manifest)
        return NULL;
    p = manifest;
    skip_ws(&p);
    if (*p != '[')
        return NULL;
    p++;

    arr = malloc(cap * sizeof(string));
    if (!arr)
        return NULL;

    skip_ws(&p);
    if (*p == ']') {
        free(arr);
        return NULL;
    }

    for (;;) {
        char *s;

        skip_ws(&p);
        s = parse_string(&p);
        if (!s) {
            for (size_t i = 0; i < n; i++)
                free(arr[i]);
            free(arr);
            return NULL;
        }
        if (n + 1 >= cap) {
            string *na = malloc(cap * 2 * sizeof(string));
            if (!na) {
                free(s);
                for (size_t i = 0; i < n; i++)
                    free(arr[i]);
                free(arr);
                return NULL;
            }
            memcpy(na, arr, n * sizeof(string));
            free(arr);
            arr = na;
            cap *= 2;
        }
        arr[n++] = s;

        skip_ws(&p);
        if (*p == ',') {
            p++;
            continue;
        }
        if (*p == ']') {
            p++;
            break;
        }
        for (size_t i = 0; i < n; i++)
            free(arr[i]);
        free(arr);
        return NULL;
    }
    arr[n] = NULL;
    return arr;
}

void exec_list(string cmd)
{
    if (cmd)
        syscall(EXEC, cmd);
}
