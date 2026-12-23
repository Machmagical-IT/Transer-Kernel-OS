#include <stdint.h>
#include "fs.h"
#include "gdt.h"

#define SYS_LISTDIST 1
#define SYS_READFILE 2
#define SYS_EXEC     3
#define SYS_WRITE    4
#define SYS_EXIT     5

#define VGA_COLS 80
#define VGA_ROWS 25
#define VGA_ATTR 0x0A

static volatile uint16_t *const vga = (volatile uint16_t *)0xB8000;
static int con_row = 2;
static int con_col;

static char list_name_buf[2048];
static char *list_ptrs[64];
static char read_buf[65536];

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
        return;
    }
    if (ch == '\n') {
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
}

static void con_write(const char *buf, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++)
        con_putc(buf[i]);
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
    case SYS_EXEC:
        return 0;
    case SYS_WRITE: {
        const char *buf = (const char *)(uintptr_t)a1;

        if (!buf)
            return 0;
        con_write(buf, (uint32_t)a2);
        return a2;
    }
    case SYS_EXIT:
        return_to_kernel();
    default:
        break;
    }
    return (uint64_t)-1;
}
