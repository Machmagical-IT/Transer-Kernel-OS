.intel_syntax noprefix

.section .text
.global isr_syscall
.code64

isr_syscall:
    push rbx
    push rbp
    push r11
    push r10
    push r9
    push r8
    push rdi
    push rsi
    push rdx
    push rcx
    push rax

    mov rdi, [rsp]
    mov rsi, [rsp + 32]
    mov rdx, [rsp + 24]
    mov rcx, [rsp + 16]
    mov rbx, rsp
    and rsp, -16
    call syscall_handler
    mov rsp, rbx
    mov [rsp], rax

    pop rax
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    pop r8
    pop r9
    pop r10
    pop r11
    pop rbp
    pop rbx
    iretq
