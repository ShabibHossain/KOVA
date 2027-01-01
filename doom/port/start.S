.section .text.start
.globl _start
_start:
    mov %eax, %esi          /* framebuffer */
    mov $__bss_start, %edi
    mov $__bss_end, %ecx
    sub %edi, %ecx
    xor %eax, %eax
    cld
    rep stosb
    fninit
    push %ebx               /* WAD size */
    push %esi
    call kmain
1:  hlt
    jmp 1b
