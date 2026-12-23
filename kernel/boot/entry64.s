.intel_syntax noprefix

.section .text.start, "ax"
.global _start
.code64

_start:
    cli
    cld
    mov rsp, 0x90000
    and rsp, -16
    xor rbp, rbp

    /* rdi 由引导程序填入: BootInfo 地址 (0x5000) */
    call kmain

.halt:
    hlt
    jmp .halt
