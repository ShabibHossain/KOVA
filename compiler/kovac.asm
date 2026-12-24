default rel
global _start

section .data
head:
    db "bits 16",10,"org 0x7c00",10
    db "xor ax, ax",10,"mov ds, ax",10,"cld",10
    db "mov si, msg",10
    db "p: lodsb",10,"test al, al",10,"jz h",10
    db "mov ah, 0x0e",10,"xor bh, bh",10,"int 0x10",10,"jmp p",10
    db "h: hlt",10,"jmp h",10,"msg:",10
headlen equ $-head
tail:
    db "db 0",10,"times 510-($-$$) db 0",10,"dw 0xaa55",10
taillen equ $-tail

section .bss
buf resb 65536
num resb 8

section .text
_start:
    xor r12, r12
read:
    xor eax, eax
    xor edi, edi
    lea rsi, [buf]
    add rsi, r12
    mov edx, 65535
    sub rdx, r12
    syscall
    test rax, rax
    jle ready
    add r12, rax
    jmp read
ready:
    lea rsi, [head]
    mov edx, headlen
    call write
    lea rbx, [buf]
line:
    mov al, [rbx]
    test al, al
    jz done
    cmp al, ' '
    je indent
    cmp al, 9
    je indent
    cmp dword [rbx], "show"
    jne skip
    cmp word [rbx+4], "<!"
    jne skip
    add rbx, 6
char:
    mov al, [rbx]
    test al, al
    jz done
    cmp al, 10
    je skip
    cmp al, '\'
    jne quote
    cmp byte [rbx+1], '!'
    jne put
    inc rbx
    mov al, '!'
    jmp put
quote:
    cmp al, '!'
    jne put
    cmp byte [rbx+1], '>'
    je newline
put:
    call emit
    inc rbx
    jmp char
newline:
    mov al, 13
    call emit
    mov al, 10
    call emit
skip:
    mov al, [rbx]
    test al, al
    jz done
    inc rbx
    cmp al, 10
    jne skip
    jmp line
indent:
    inc rbx
    jmp line
done:
    lea rsi, [tail]
    mov edx, taillen
    call write
    mov eax, 60
    xor edi, edi
    syscall

; al = byte, prints "db N"
emit:
    movzx eax, al
    lea rdi, [num+7]
    mov byte [rdi], 10
    mov ecx, 10
digit:
    xor edx, edx
    div ecx
    add dl, '0'
    dec rdi
    mov [rdi], dl
    test eax, eax
    jnz digit
    sub rdi, 3
    mov byte [rdi], 'd'
    mov byte [rdi+1], 'b'
    mov byte [rdi+2], ' '
    mov rsi, rdi
    lea rdx, [num+8]
    sub rdx, rdi
    call write
    ret

write:
    mov eax, 1
    mov edi, 1
    syscall
    ret