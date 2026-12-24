#include <stddef.h>
#include <stdint.h>

#define SYS_WRITE 4
#define SYS_EXIT  5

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

static void putstr(const char *s)
{
    size_t len = 0;

    while (s[len])
        len++;
    raw_syscall(SYS_WRITE, (long)(uintptr_t)s, (long)len, 0);
}

int main(void)
{
    putstr("hello: exec'd tapp running!\n");
    putstr("EXEC syscall works.\n");
    return 0;
}
