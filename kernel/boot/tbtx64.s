[BITS 16]
[ORG 0x7C00]

KERNEL_LBA       equ 1
KERNEL_LOAD_ADDR equ 0x100000
STAGE_SEG        equ 0x1000

PML4_ADDR        equ 0x1000
PDPT_ADDR        equ 0x2000
PD_ADDR          equ 0x3000

BOOTINFO_ADDR    equ 0x5000
TSFS_START_LBA   equ 32776

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    mov [boot_drive], dl

    mov ax, 0x0003
    int 0x10

    mov ax, [kernel_sectors]
    mov [remaining], ax
    mov si, dap
.read:
    mov ax, [remaining]
    test ax, ax
    jz .loaded
    mov cx, 64
    cmp ax, cx
    jae .cnt_ok
    mov cx, ax
.cnt_ok:
    mov [dap_sectors], cx
    mov [batch_cnt], cx
    mov ah, 0x42
    mov dl, [boot_drive]
    mov si, dap
    int 0x13
    jc disk_error
    mov ax, [batch_cnt]
    sub [remaining], ax
    movzx eax, ax
    add dword [dap_lba], eax
    shl ax, 5
    add [dap_segment], ax
    jmp .read
.loaded:
    call enable_a20
    call get_e820
    call fill_bootinfo
    call enter_protected_mode

enable_a20:
    in al, 0x92
    or al, 0x02
    and al, 0xFE
    out 0x92, al
    ret

get_e820:
    mov di, 0x6004
    xor ebx, ebx
    xor bp, bp
.loop:
    mov eax, 0xE820
    mov ecx, 24
    mov edx, 0x534D4150
    int 0x15
    jc .done
    cmp eax, 0x534D4150
    jne .done
    test ebx, ebx
    jz .done
    add di, 24
    inc bp
    jmp .loop
.done:
    mov [0x6000], bp
    ret

fill_bootinfo:
    mov dword [BOOTINFO_ADDR + 0], 0x4F535542
    mov dword [BOOTINFO_ADDR + 4], KERNEL_LOAD_ADDR
    movzx eax, word [kernel_sectors]
    shl eax, 9
    mov dword [BOOTINFO_ADDR + 8], eax
    movzx eax, byte [boot_drive]
    mov dword [BOOTINFO_ADDR + 12], eax
    mov dword [BOOTINFO_ADDR + 16], 0x6000
    mov dword [BOOTINFO_ADDR + 20], 0xB8000
    mov dword [BOOTINFO_ADDR + 24], TSFS_START_LBA
    ret

enter_protected_mode:
    cli
    lgdt [gdt_desc]
    mov eax, cr0
    or eax, 0x1
    mov cr0, eax
    o32 jmp 0x08:pm32_start

disk_error:
    hlt
    jmp disk_error

boot_drive: db 0
batch_cnt:  dw 0
remaining:  dw 0

align 8
dap:
    db 0x10
    db 0x00
dap_sectors: dw 0
dap_offset:  dw 0
dap_segment: dw STAGE_SEG
dap_lba:     dq KERNEL_LBA

align 8
gdt:
    dq 0x0000000000000000
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
    dq 0x00AF9A000000FFFF
gdt_end:
gdt_desc:
    dw gdt_end - gdt - 1
    dd gdt

[BITS 32]
pm32_start:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    movzx ecx, word [kernel_sectors]
    shl ecx, 9
    add ecx, 3
    shr ecx, 2
    mov esi, 0x10000
    mov edi, KERNEL_LOAD_ADDR
    cld
    rep movsd

    mov edi, PML4_ADDR
    mov ecx, 0x3000 / 4
    xor eax, eax
    rep stosd

    mov dword [PML4_ADDR], PDPT_ADDR | 0x07
    mov dword [PDPT_ADDR], PD_ADDR | 0x07

    mov edi, PD_ADDR
    mov eax, 0x00000087
    mov ecx, 512
.fill_pd:
    mov dword [edi], eax
    mov dword [edi+4], 0
    add eax, 0x200000
    add edi, 8
    loop .fill_pd

    mov eax, cr4
    or eax, 0x20
    mov cr4, eax

    mov eax, PML4_ADDR
    mov cr3, eax

    mov ecx, 0xC0000080
    rdmsr
    or eax, 0x100
    wrmsr

    mov edi, BOOTINFO_ADDR
    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax

    jmp 0x18:KERNEL_LOAD_ADDR

times 0x1F0 - ($ - $$) db 0
kernel_sectors: dw 0
times 510 - ($ - $$) db 0
dw 0xAA55
