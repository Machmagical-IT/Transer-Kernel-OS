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

    lea rdi, [rip + __bss_start]
    lea rcx, [rip + __bss_end]
    sub rcx, rdi
    xor eax, eax
    rep stosb

    mov edi, 0x5000
    call kmain

.halt:
    hlt
    jmp .halt
