.intel_syntax noprefix

.section .bss
.align 8
kernel_resume_rsp:
    .quad 0

.section .text
.global enter_user
.global return_to_kernel
.code64

enter_user:
    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov qword ptr [rip + kernel_resume_rsp], rsp

    mov ax, 0x1B
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push 0x1B
    push rsi
    push 0x202
    push 0x23
    push rdi
    iretq

return_to_kernel:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov rsp, qword ptr [rip + kernel_resume_rsp]
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp
    sti
    ret
