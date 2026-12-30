# int guard_setjmp(GuardBuf* b): saves ebx, esi, edi, ebp, esp (after return), eip (return address); returns 0.
    .text
    .globl _guard_setjmp
_guard_setjmp:
    movl   4(%esp), %eax
    movl   %ebx, 0(%eax)
    movl   %esi, 4(%eax)
    movl   %edi, 8(%eax)
    movl   %ebp, 12(%eax)
    leal   4(%esp), %ecx
    movl   %ecx, 16(%eax)
    movl   (%esp), %ecx
    movl   %ecx, 20(%eax)
    xorl   %eax, %eax
    ret
