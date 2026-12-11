BITS 64
section .text
global _start
extern main
_start:
    mov rdi, [rsp]      ; argc
    mov rsi, [rsp+8]    ; argv
    call main
    mov rdi, rax
    mov rax, 60
    syscall
