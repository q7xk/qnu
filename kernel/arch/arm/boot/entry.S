.section .text
.global _start
_start:
    ldr sp, =stack_top
    bl kmain
1:  wfe
    b 1b
.section .bss
.align 16
stack_bottom:
    .skip 65536
stack_top:
