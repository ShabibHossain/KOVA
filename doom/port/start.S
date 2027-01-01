/* KOVA calls 0x1000000 once per frame: eax=cmd ebx=wad size ecx=key queue edx=mouse dx esi=buttons.
   Returns eax=0 running or 2 quit, ebx=the 320x200 frame. */
.section .text.start
.globl _start, doom_quit
_start:
    mov %esp, exit_esp
    test %eax, %eax
    jnz 1f
    push %eax
    push %ecx
    mov $__bss_start, %edi
    mov $__bss_end, %ecx
    sub %edi, %ecx
    xor %eax, %eax
    cld
    rep stosb
    fninit
    pop %ecx
    pop %eax
1:  cld
    push %esi
    push %edx
    push %ecx
    push %ebx
    push %eax
    call dg_entry
    add $20, %esp
    mov DG_ScreenBuffer, %ebx
    ret
doom_quit:
    mov exit_esp, %esp
    mov $2, %eax
    xor %ebx, %ebx
    ret
.section .data
exit_esp: .long 0
