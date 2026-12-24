#include <stdint.h>
#include "fs.h"
#include "gdt.h"
#include "elf.h"
#include "kstring.h"
#include "keyboard.h"

#define SYS_LISTDIST 1
#define SYS_READFILE 2
#define SYS_EXEC     3
#define SYS_WRITE    4
#define SYS_EXIT     5
#define SYS_READLINE 6
#define SYS_LISTDIR  7
#define SYS_CLEAR    8

#define VGA_COLS 80
#define VGA_ROWS 25
#define VGA_ATTR 0x0A

#define EXEC_MAX_DEPTH 4
#define USER_STACK_SIZE 65536u
#define KERN_STACK_SIZE 16384u
#define KERN_STACK_GUARD 0x100u
#define USER_IMG_BASE 0x3F0000ULL
#define USER_IMG_SIZE 0x40000u

static volatile uint16_t *const vga = (volatile uint16_t *)0xB8000;
static int con_row = 2;
static int con_col;

static char list_name_buf[2048];
static char *list_ptrs[64];
static char read_buf[65536];

static uint8_t exec_elf_buf[65536] __attribute__((aligned(16)));
static char exec_path_buf[256];
static uint8_t user_img_snap[EXEC_MAX_DEPTH][USER_IMG_SIZE] __attribute__((aligned(16)));
static uint8_t user_stacks[EXEC_MAX_DEPTH][USER_STACK_SIZE] __attribute__((aligned(16)));
static uint8_t kern_stacks[EXEC_MAX_DEPTH][KERN_STACK_SIZE] __attribute__((aligned(16)));
static int exec_depth;

uint64_t kernel_resume_rsp;

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static void con_update_cursor(void)
{
    uint16_t pos = (uint16_t)(con_row * VGA_COLS + con_col);

    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)((pos >> 8) & 0xFF));
}

static void con_scroll(void)
{
    for (int r = 1; r < VGA_ROWS - 1; r++)
        for (int c = 0; c < VGA_COLS; c++)
            vga[r * VGA_COLS + c] = vga[(r + 1) * VGA_COLS + c];
    for (int c = 0; c < VGA_COLS; c++)
        vga[(VGA_ROWS - 1) * VGA_COLS + c] = (uint16_t)((VGA_ATTR << 8) | ' ');
    con_row = VGA_ROWS - 1;
}

static void con_putc(char ch)
{
    if (ch == '\r') {
        con_col = 0;
    } else if (ch == '\n') {
        con_col = 0;
        con_row++;
    } else {
        vga[con_row * VGA_COLS + con_col] =
            (uint16_t)((VGA_ATTR << 8) | (uint8_t)ch);
        con_col++;
        if (con_col >= VGA_COLS) {
            con_col = 0;
            con_row++;
        }
    }
    if (con_row >= VGA_ROWS)
        con_scroll();
    con_update_cursor();
}

static void con_backspace(void)
{
    if (con_col > 0) {
        con_col--;
        vga[con_row * VGA_COLS + con_col] =
            (uint16_t)((VGA_ATTR << 8) | ' ');
        con_update_cursor();
    }
}

static void con_clear(void)
{
    for (int r = 1; r < VGA_ROWS; r++)
        for (int c = 0; c < VGA_COLS; c++)
            vga[r * VGA_COLS + c] = (uint16_t)((VGA_ATTR << 8) | ' ');
    con_row = 1;
    con_col = 0;
    con_update_cursor();
}

static void con_write(const char *buf, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
        con_putc(buf[i]);
}

static int con_readline(char *buf, uint32_t cap)
{
    uint32_t len = 0;

    if (!buf || cap == 0)
        return -1;
    for (;;) {
        int ch;

        ch = kbd_getchar();
        if (ch == '\n' || ch == '\r') {
            con_putc('\n');
            break;
        }
        if (ch == '\b' || ch == 0x7F) {
            if (len > 0) {
                len--;
                con_backspace();
            }
            continue;
        }
        if (ch == '\t')
            ch = ' ';
        if (ch < 0x20 || ch > 0x7E)
            continue;
        if (len + 1 < cap) {
            buf[len++] = (char)ch;
            con_putc((char)ch);
        }
    }
    buf[len] = '\0';
    return (int)len;
}

static int exec_to_user(const char *path)
{
    uint32_t len = 0;
    uint64_t entry = 0;
    uint64_t user_sp;
    uint64_t prev_rsp0;
    uint64_t prev_resume;
    int parent_depth = exec_depth;
    int child_depth = parent_depth + 1;

    if (child_depth >= EXEC_MAX_DEPTH)
        return -1;
    if (fs_read_file(path, exec_elf_buf, sizeof(exec_elf_buf), &len) != 0)
        return -1;

    memcpy(user_img_snap[parent_depth], (const void *)(uintptr_t)USER_IMG_BASE,
           USER_IMG_SIZE);

    if (elf_load(exec_elf_buf, len, &entry) != 0) {
        memcpy((void *)(uintptr_t)USER_IMG_BASE,
               user_img_snap[parent_depth], USER_IMG_SIZE);
        return -1;
    }

    user_sp = ((uint64_t)(user_stacks[child_depth] + USER_STACK_SIZE)) & ~0xFULL;

    prev_rsp0 = gdt_get_rsp0();
    gdt_set_rsp0(((uint64_t)(kern_stacks[child_depth] + KERN_STACK_SIZE - KERN_STACK_GUARD)) & ~0xFULL);

    prev_resume = kernel_resume_rsp;
    exec_depth = child_depth;
    exec_switch(kern_stacks[child_depth], KERN_STACK_SIZE, entry, user_sp);
    exec_depth = parent_depth;
    kernel_resume_rsp = prev_resume;
    gdt_set_rsp0(prev_rsp0);

    memcpy((void *)(uintptr_t)USER_IMG_BASE, user_img_snap[parent_depth],
           USER_IMG_SIZE);
    return 0;
}

static void copy_user_path(char *dst, uint32_t cap, const char *src)
{
    uint32_t i = 0;

    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (i + 1 < cap && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

uint64_t syscall_handler(uint64_t num, uint64_t a1, uint64_t a2, uint64_t a3)
{
    (void)a3;

    switch (num) {
    case SYS_LISTDIST: {
        int n = fs_list_dir("/", list_name_buf, sizeof(list_name_buf),
                            list_ptrs, 63);

        if (n < 0)
            return 0;
        list_ptrs[n] = 0;
        return (uint64_t)(uintptr_t)list_ptrs;
    }
    case SYS_READFILE: {
        const char *path = (const char *)(uintptr_t)a1;
        uint32_t len = 0;

        if (!path)
            return 0;
        if (fs_read_file(path, read_buf, sizeof(read_buf) - 1, &len) != 0)
            return 0;
        read_buf[len] = '\0';
        return (uint64_t)(uintptr_t)read_buf;
    }
    case SYS_EXEC: {
        const char *path = (const char *)(uintptr_t)a1;

        if (!path)
            return (uint64_t)-1;
        copy_user_path(exec_path_buf, sizeof(exec_path_buf), path);
        if (exec_path_buf[0] == '\0')
            return (uint64_t)-1;
        return exec_to_user(exec_path_buf) == 0 ? 0 : (uint64_t)-1;
    }
    case SYS_WRITE: {
        const char *buf = (const char *)(uintptr_t)a1;

        if (!buf)
            return 0;
        con_write(buf, (uint32_t)a2);
        return a2;
    }
    case SYS_READLINE:
        return (uint64_t)con_readline((char *)(uintptr_t)a1, (uint32_t)a2);
    case SYS_LISTDIR: {
        const char *path = (const char *)(uintptr_t)a1;
        int n;

        if (!path || !path[0])
            path = "/";
        n = fs_list_dir(path, list_name_buf, sizeof(list_name_buf),
                        list_ptrs, 63);
        if (n < 0)
            return 0;
        list_ptrs[n] = 0;
        return (uint64_t)(uintptr_t)list_ptrs;
    }
    case SYS_CLEAR:
        con_clear();
        return 0;
    case SYS_EXIT:
        return_to_kernel();
    default:
        break;
    }
    return (uint64_t)-1;
}
