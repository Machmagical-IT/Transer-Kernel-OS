#include <stdint.h>

#define E820_COUNT_ADDR   0x6000u
#define E820_ENTRIES_ADDR 0x6004u

#define PAGE_SIZE         4096u
#define BITS_PER_WORD     32u

#define VGA_COLS 80
#define VGA_ROWS 25
#define VGA_ATTR 0x0A

static volatile uint16_t *const vga = (volatile uint16_t *)0xB8000;

static void putc_at(int row, int col, char c)
{
    vga[row * VGA_COLS + col] = (uint16_t)((VGA_ATTR << 8) | (uint8_t)c);
}

static void print(int row, int col, const char *s)
{
    while (*s && col < VGA_COLS)
        putc_at(row, col++, *s++);
}

static void clear_screen(void)
{
    for (int r = 0; r < VGA_ROWS; r++)
        for (int c = 0; c < VGA_COLS; c++)
            putc_at(r, c, ' ');
}

static uint32_t get_mm_size(void)
{
    uint16_t count = *(volatile uint16_t *)E820_COUNT_ADDR;
    uint64_t total = 0;

    for (uint16_t i = 0; i < count; i++) {
        const volatile uint32_t *e =
            (const volatile uint32_t *)(uintptr_t)(E820_ENTRIES_ADDR + (uint32_t)i * 24u);

        uint32_t base_lo = e[0];
        uint32_t base_hi = e[1];
        uint32_t len_lo = e[2];
        uint32_t len_hi = e[3];
        uint32_t type   = e[4];

        if (type != 1)
            continue;

        uint64_t base = ((uint64_t)base_hi << 32) | base_lo;
        uint64_t len  = ((uint64_t)len_hi << 32) | len_lo;

        if (base >= 0x100000000ULL)
            continue;
        if (base + len > 0x100000000ULL)
            len = 0x100000000ULL - base;

        total += len;
    }

    return (uint32_t)total;
}

static uint32_t mmSize;
static uint32_t total_pages;
static uint32_t bitmap_words;

static uint32_t bitmap[32768];

static uint32_t p, m;

static inline void set_bit(uint32_t word, uint32_t bit)
{
    bitmap[word] |= (1u << bit);
}

static inline void clear_bit(uint32_t word, uint32_t bit)
{
    bitmap[word] &= ~(1u << bit);
}

static inline int test_bit(uint32_t word, uint32_t bit)
{
    return (bitmap[word] >> bit) & 1u;
}

void mark_page_alloc(uint32_t page_start, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        uint32_t page = page_start + i;
        if (page >= total_pages)
            break;
        set_bit(page / BITS_PER_WORD, page % BITS_PER_WORD);
    }
}

void mark_page_free(uint32_t page_start, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        uint32_t page = page_start + i;
        if (page >= total_pages)
            break;
        clear_bit(page / BITS_PER_WORD, page % BITS_PER_WORD);
    }
}

uint32_t free_pages(void)
{
    uint32_t cnt = 0;
    for (uint32_t w = 0; w < bitmap_words; w++) {
        uint32_t bits = ~bitmap[w];
        if (w == bitmap_words - 1) {
            uint32_t valid = total_pages % BITS_PER_WORD;
            if (valid != 0)
                bits &= (1u << valid) - 1u;
        }
        while (bits) {
            cnt += bits & 1u;
            bits >>= 1;
        }
    }
    return cnt;
}

void pmm_init(void)
{
    mmSize = get_mm_size();
    total_pages = mmSize / PAGE_SIZE;
    bitmap_words = (total_pages + BITS_PER_WORD - 1u) / BITS_PER_WORD;

    for (p = 0; p < bitmap_words; p++)
        bitmap[p] = 0;

    uint32_t valid = total_pages % BITS_PER_WORD;
    if (valid != 0) {
        bitmap[bitmap_words - 1] |= ~((1u << valid) - 1u);
    }

    mark_page_alloc(0, 256);
    mark_page_alloc(256, 3840);

    uint32_t bitmap_base_page = (uint32_t)((uintptr_t)bitmap) / PAGE_SIZE;
    uint32_t bitmap_pages = (bitmap_words * sizeof(uint32_t) + PAGE_SIZE - 1u) / PAGE_SIZE;
    mark_page_alloc(bitmap_base_page, bitmap_pages);

    uint32_t free = free_pages();
    (void)free;
}

uintptr_t pmm_alloc_page(void)
{
    for (p = 0; p < bitmap_words; p++) {
        if (bitmap[p] != 0xFFFFFFFFu) {
            for (m = 0; m < BITS_PER_WORD; m++) {
                if (!test_bit(p, m)) {
                    uint32_t page = p * BITS_PER_WORD + m;
                    if (page >= total_pages)
                        break;
                    set_bit(p, m);
                    return (uintptr_t)page * PAGE_SIZE;
                }
            }
        }
    }

    clear_screen();
    print(0, 0, "PMM: out of memory :(");
    return 0;
}

void pmm_free_page(uintptr_t phys)
{
    uint32_t page = (uint32_t)(phys / PAGE_SIZE);
    if (page < total_pages)
        clear_bit(page / BITS_PER_WORD, page % BITS_PER_WORD);
}
