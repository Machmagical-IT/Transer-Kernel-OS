CC      := gcc
LD      := ld
OBJCOPY := objcopy
NASM    := nasm
PYTHON  := python3

CFLAGS  := -m64 -ffreestanding -fno-pie -fno-stack-protector -mno-red-zone \
           -mgeneral-regs-only -fno-asynchronous-unwind-tables -O2 -Wall -Wextra \
           -I kernel/include -I kernel/cpu -I kernel/sched
LDFLAGS := -nostdlib -T kernel/linker.ld -z max-page-size=0x1000

BUILD   := build
ROOTFS  := rootfs
TSFS_SIZE_MB ?= 16
TSFS_INODES  ?= 1024

OBJS    := $(BUILD)/entry64.o $(BUILD)/kernelmain.o \
           $(BUILD)/idt.o $(BUILD)/pic.o $(BUILD)/pit.o \
           $(BUILD)/timer.o $(BUILD)/timer_isr.o $(BUILD)/switch.o \
           $(BUILD)/task.o $(BUILD)/sched.o $(BUILD)/pmm.o \
           $(BUILD)/mem.o $(BUILD)/gdt.o $(BUILD)/user_entry.o \
           $(BUILD)/ata.o $(BUILD)/keyboard.o $(BUILD)/tsfs.o $(BUILD)/elf.o \
           $(BUILD)/syscall.o $(BUILD)/syscall_entry.o
ROOTFS_FILES := $(shell find $(ROOTFS) -type f 2>/dev/null)

.PHONY: all image clean
all: image

image: $(BUILD)/disk.img

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/entry64.o: kernel/boot/entry64.s | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernelmain.o: kernel/boot/kernelmain.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: kernel/cpu/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/task.o: kernel/sched/task.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/sched.o: kernel/sched/sched.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/pmm.o: kernel/mm/pmm.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/mem.o: kernel/mm/mem.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/ata.o: kernel/drivers/ata.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/keyboard.o: kernel/drivers/keyboard.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/tsfs.o: kernel/fs/tsfs.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/elf.o: kernel/fs/elf.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/syscall.o: kernel/syscall/syscall.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/syscall_entry.o: kernel/syscall/syscall_entry.s | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/user_entry.o: kernel/cpu/user_entry.s | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/timer_isr.o: kernel/cpu/timer_isr.s | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/switch.o: kernel/cpu/switch.s | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJS) kernel/linker.ld
	$(LD) $(LDFLAGS) $(OBJS) -o $@

$(BUILD)/kernel.bin: $(BUILD)/kernel.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/boot.bin: kernel/boot/tbtx64.s | $(BUILD)
	$(NASM) -f bin $< -o $@

$(BUILD)/tsfs.img: tools/mkfs_tsfs.py kernel/include/tsfs.h $(ROOTFS_FILES) | $(BUILD)
	$(PYTHON) tools/mkfs_tsfs.py --root $(ROOTFS) --output $@ \
		--size-mb $(TSFS_SIZE_MB) --inodes $(TSFS_INODES)

$(BUILD)/disk.img: tools/mkimg.py $(BUILD)/boot.bin $(BUILD)/kernel.bin $(BUILD)/tsfs.img
	$(PYTHON) tools/mkimg.py --boot $(BUILD)/boot.bin --kernel $(BUILD)/kernel.bin \
		--tsfs $(BUILD)/tsfs.img --output $@

clean:
	rm -rf $(BUILD)
