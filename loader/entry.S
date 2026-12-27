.text
.globl _start
.type _start,@function
_start:
    xor %ebp,%ebp
    mov %rsp,%rdi
    call bootstrap
    ud2

.globl enter
.type enter,@function
enter:
    # Leave the finalizer in rdx for the target's crt1.
    mov %rsi,%rsp
    xor %ebp,%ebp
    jmp *%rdi

.globl os
.type os,@function
os:
    mov %rdi,%rax
    mov %rsi,%rdi
    mov %rdx,%rsi
    mov %rcx,%rdx
    mov %r8,%r10
    mov %r9,%r8
    mov 8(%rsp),%r9
    syscall
    ret
.section .note.GNU-stack,"",@progbits
