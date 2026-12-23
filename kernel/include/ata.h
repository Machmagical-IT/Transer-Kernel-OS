#ifndef TS_ATA_H
#define TS_ATA_H

#include <stdint.h>

int ata_read_sector(uint32_t lba, void *buf);
int ata_read_sectors(uint32_t lba, uint32_t count, void *buf);

#endif
