.intel_syntax noprefix
.section .text.start, "ax"
.global _start
.code64

_start:
    and rsp, -16
    call main
    mov edi, eax
    mov eax, 5
    int 0x80
.halt:
    jmp .halt
