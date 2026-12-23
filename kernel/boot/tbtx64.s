[BITS 16]
[ORG 0x7C00]

KERNEL_LBA       equ 1
KERNEL_SECTORS   equ 32768
KERNEL_LOAD_ADDR equ 0x100000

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

    mov si, msg_stage1
    call print_string

    mov ah, 0x42
    mov dl, [boot_drive]
    mov si, dap
    int 0x13
    jc disk_error

    call enable_a20
    call copy_kernel_high

    call get_e820
    call fill_bootinfo
    call enter_protected_mode

enable_a20:
    in al, 0x92
    or al, 0x02
    and al, 0xFE
    out 0x92, al
    ret

copy_kernel_high:
    push ds
    push es
    mov ax, 0x1000
    mov ds, ax
    mov ax, 0xF000
    mov es, ax
    pop es
    pop ds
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
    mov dword [BOOTINFO_ADDR + 8], KERNEL_SECTORS * 512
    movzx eax, byte [boot_drive]
    mov dword [BOOTINFO_ADDR + 12], eax
    mov dword [BOOTINFO_ADDR + 16], 0x6000
    mov dword [BOOTINFO_ADDR + 20], 0xB8000
    mov dword [BOOTINFO_ADDR + 24], TSFS_START_LBA
    ret

enter_protected_mode:
    cli
    lgdt [gdt32_desc]
    mov eax, cr0
    or eax, 0x1
    mov cr0, eax
    jmp 0x08:pm32_start

print_string:
    push ax
    push bx
.loop:
    lodsb
    or al, al
    jz .done
    mov ah, 0x0E
    mov bx, 0x0007
    int 0x10
    jmp .loop
.done:
    pop bx
    pop ax
    ret

disk_error:
    mov si, msg_err
    call print_string
    jmp $

boot_drive: db 0

dap:
    db 0x10
    db 0x00
    dw KERNEL_SECTORS
    dw 0x0000
    dw 0x1000
    dq KERNEL_LBA

msg_stage1: db "Stage1: loading kernel...", 13, 10, 0
msg_err:    db "Disk error!", 13, 10, 0

align 8
gdt32:
    dq 0x0000000000000000
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
gdt32_end:
gdt32_desc:
    dw gdt32_end - gdt32 - 1
    dd gdt32

[BITS 32]
pm32_start:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    mov esi, 0x10000
    mov edi, KERNEL_LOAD_ADDR
    mov ecx, KERNEL_SECTORS * 512 / 4
    cld
    rep movsd

    mov edi, 0x1000
    mov ecx, 0x3000 / 4
    xor eax, eax
    rep stosd

    mov dword [PML4_ADDR], PDPT_ADDR | 0x03
    mov dword [PDPT_ADDR], PD_ADDR | 0x03

    mov edi, PD_ADDR
    mov eax, 0x00000083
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

    mov eax, cr0
    or eax, 0x80000000
    mov cr0, eax

    jmp 0x18:lm64_start

align 8
gdt64:
    dq 0x0000000000000000
    dq 0x00CF9A000000FFFF
    dq 0x00CF92000000FFFF
    dq 0x00AF9A000000FFFF
    dq 0x00CF92000000FFFF
gdt64_end:
gdt64_desc:
    dw gdt64_end - gdt64 - 1
    dd gdt64

[BITS 64]
lm64_start:
    lgdt [gdt64_desc]
    mov ax, 0x20
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    mov rsp, 0x90000

    mov rdi, BOOTINFO_ADDR

    mov rax, KERNEL_LOAD_ADDR
    jmp rax

    jmp $

times 510 - ($ - $$) db 0
dw 0xAA55