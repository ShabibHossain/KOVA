; doom>  loads the 32-bit Doom image (disk sector 2048, built by doom/port/build.sh),
; leaves real mode for good and runs it. Returns only if there is no Doom on the disk.
DOOMSEC equ 2048
APPBASE equ 0x20000             ; apps are loaded at 0x2000:0
doomboot:
        pushad
        mov dword [dlba], DOOMSEC
        mov word [dcount], 1
        call dread
        jc .no
        mov ax, 0x3000
        mov es, ax
        cmp dword [es:0], 'KDOM'
        jne .no
        mov eax, [es:4]         ; code sectors
        mov [dcode], eax
        mov eax, [es:8]         ; WAD sectors
        mov [dwad], eax
        mov eax, [es:12]
        mov [dwadlen], eax
        inc dword [dlba]
        mov edi, 0x1000000
        mov ebp, [dcode]
        call dload
        jc .no
        mov edi, 0x2000000
        mov ebp, [dwad]
        call dload
        jc .no
        cli
        mov al, 0xFF            ; no interrupts from here on: Doom polls
        out 0x21, al
        out 0xA1, al
        lgdt [cs:dgdtr]
        mov eax, cr0
        or al, 1
        mov cr0, eax
        jmp dword 0x08:(APPBASE + dpm)
.no:    xor ax, ax
        mov es, ax
        popad
        ret

dload:                          ; ebp sectors from [dlba] to linear edi
.l:     test ebp, ebp
        jz .ok
        mov eax, 64
        cmp ebp, eax
        jae .n
        mov eax, ebp
.n:     mov [dcount], ax
        call dread
        jc .r
        call unreal
        movzx ecx, word [dcount]
        sub ebp, ecx
        add [dlba], ecx
        shl ecx, 7              ; dwords
        mov esi, 0x30000
.c:     mov eax, [fs:esi]
        mov [fs:edi], eax
        add esi, 4
        add edi, 4
        dec ecx
        jnz .c
        jmp .l
.ok:    clc
.r:     ret

dread:  mov si, ddapk
        mov ah, 0x42
        mov dl, [ss:0x5f0]
        int 0x13
        ret

bits 32
dpm:    mov ax, 0x10
        mov ds, ax
        mov es, ax
        mov fs, ax
        mov gs, ax
        mov ss, ax
        mov esp, 0x7FFF000
        mov eax, [APPBASE + lfb]
        mov ebx, [APPBASE + dwadlen]
        mov ecx, 0x1000000
        jmp ecx
bits 16

dgdt:   dq 0, 0x00CF9A000000FFFF, 0x00CF92000000FFFF
dgdtr:  dw 23
        dd APPBASE + dgdt
ddapk:  db 16, 0
dcount: dw 0, 0, 0x3000
dlba:   dq 0
dcode:  dd 0
dwad:   dd 0
dwadlen: dd 0
