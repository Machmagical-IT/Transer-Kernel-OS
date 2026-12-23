#include <stdint.h>
#include "ata.h"

#define ATA_DATA       0x1F0
#define ATA_STATUS     0x1F7
#define ATA_COMMAND    0x1F7
#define ATA_DRIVE      0x1F6
#define ATA_COUNT      0x1F2
#define ATA_LBA_LO     0x1F3
#define ATA_LBA_MID    0x1F4
#define ATA_LBA_HI     0x1F5
#define ATA_ALT_STATUS 0x3F6

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline uint16_t inw(uint16_t port)
{
    uint16_t value;

    __asm__ volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void ata_delay(void)
{
    inb(ATA_ALT_STATUS);
    inb(ATA_ALT_STATUS);
    inb(ATA_ALT_STATUS);
    inb(ATA_ALT_STATUS);
}

static int ata_wait_bsy(void)
{
    for (uint32_t i = 0; i < 1000000u; i++) {
        if (!(inb(ATA_STATUS) & 0x80))
            return 0;
    }
    return -1;
}

static int ata_wait_drq(void)
{
    for (uint32_t i = 0; i < 1000000u; i++) {
        uint8_t st = inb(ATA_STATUS);

        if (st & 0x01)
            return -1;
        if (st & 0x08)
            return 0;
    }
    return -1;
}

int ata_read_sector(uint32_t lba, void *buf)
{
    uint16_t *p = buf;

    if (ata_wait_bsy())
        return -1;

    outb(ATA_DRIVE, (uint8_t)(0xE0 | ((lba >> 24) & 0x0F)));
    ata_delay();
    outb(ATA_COUNT, 1);
    outb(ATA_LBA_LO, (uint8_t)lba);
    outb(ATA_LBA_MID, (uint8_t)(lba >> 8));
    outb(ATA_LBA_HI, (uint8_t)(lba >> 16));
    outb(ATA_COMMAND, 0x20);

    if (ata_wait_bsy())
        return -1;
    if (ata_wait_drq())
        return -1;

    for (int i = 0; i < 256; i++)
        p[i] = inw(ATA_DATA);
    return 0;
}

int ata_read_sectors(uint32_t lba, uint32_t count, void *buf)
{
    uint8_t *p = buf;

    for (uint32_t i = 0; i < count; i++) {
        if (ata_read_sector(lba + i, p) != 0)
            return -1;
        p += 512;
    }
    return 0;
}
