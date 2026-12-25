    .text
    .globl x_ps5_syscall
    .hidden x_ps5_syscall
    .type x_ps5_syscall,@function
x_ps5_syscall:
    pushq %rbx
    movq %rsp, %rbx
    pushq %rdi
    pushq %rsi
    pushq %r8
    pushq %r9
    pushq %r10
    andq $-16, %rsp
    movq g_ps5_gadget(%rip), %r11
    call *%r11
    cmpq $-1, %rax
    je 2f
    movq -8(%rbx), %rdi
    movq -16(%rbx), %rsi
    movq -24(%rbx), %r8
    movq -32(%rbx), %r9
    movq -40(%rbx), %r10
    movq %rbx, %rsp
    popq %rbx
    clc
    ret
2:  movq g_ps5_errno(%rip), %r11
    call *%r11
    movslq (%rax), %rax
    movq -8(%rbx), %rdi
    movq -16(%rbx), %rsi
    movq -24(%rbx), %r8
    movq -32(%rbx), %r9
    movq -40(%rbx), %r10
    movq %rbx, %rsp
    popq %rbx
    stc
    ret
    .section .note.GNU-stack,"",@progbits
