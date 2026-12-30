# Stack probe for frames larger than one page (MSVC semantics: eax = bytes to allocate).
    .text
    .globl __chkstk
__chkstk:
    pushl  %ecx
    cmpl   $0x1000, %eax
    leal   8(%esp), %ecx
    jb     1f
2:
    subl   $0x1000, %ecx
    testl  %ecx, (%ecx)
    subl   $0x1000, %eax
    cmpl   $0x1000, %eax
    ja     2b
1:
    subl   %eax, %ecx
    testl  %ecx, (%ecx)
    leal   4(%esp), %eax
    movl   %ecx, %esp
    movl   -4(%eax), %ecx
    pushl  (%eax)
    subl   %esp, %eax
    ret
