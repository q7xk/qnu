.section .text
.global _start
_start:
    mov %eax, 0
    call kmain
1:  hlt
    jmp 1b
.section .bss
.align 16
stack_bottom:
    .skip 16384
stack_top:
