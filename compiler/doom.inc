; Doom in a window. The engine (disk sector 2048, doom/port) runs in 32-bit mode for one
; frame per call and comes back, so the desktop stays in charge.
;   doom>             load and start it (status byte at 0:0x5f2 becomes 1)
;   doomrun<grab>     one frame; grab=1 gives it the mouse
;   doomdraw<x y w h> scale its picture into the screen buffer, 4:3
;   doomidle>         window not in front: drop input, free the mouse
DOOMSEC equ 2048
APPBASE equ 0x20000             ; apps are loaded at 0x2000:0
doomload:
        pushad
        mov byte [ss:0x5f2], 0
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
        call hookkeys
        mov word [kqh], 0
        xor eax, eax
        xor edx, edx
        xor esi, esi
        call doomcall
.no:    xor ax, ax
        mov es, ax
        popad
        ret

doomrun:
        cmp byte [ss:0x5f2], 1
        jne doomidle
        pushad
        xor edx, edx
        xor esi, esi
        cmp word [gx], 0
        je .free
        cmp dword [bw], 0
        je .free
        cmp byte [grabbed], 0
        jne .held
        mov byte [grabbed], 1   ; remember where the pointer was
        mov ax, [bw]
        shr ax, 1
        add ax, [bx0]
        mov [ax0], ax
        mov ax, [bh_]
        shr ax, 1
        add ax, [by0]
        mov [ay0], ax
        mov word [mdx], 0
.held:  mov ax, [ax0]           ; and keep it there
        mov [mx], ax
        mov ax, [ay0]
        mov [my], ax
        xor ax, ax
        xchg ax, [mdx]
        movsx edx, ax
        movzx esi, word [mb]
        jmp .go
.free:  mov byte [grabbed], 0
.go:    mov eax, 1
        call doomcall
        popad
        ret

doomidle:
        push ax
        mov al, [kqh]
        mov [kqt], al
        mov byte [grabbed], 0
        pop ax
        ret

; eax edx esi as in doom/port/start.S
doomcall:
        pushf
        cli
        push ds
        push es
        push fs
        push gs
        mov [rmsp], sp
        mov ebx, [dwadlen]
        mov ecx, APPBASE + kqh
        lgdt [dgdtr]
        mov ebp, cr0
        or ebp, 1
        mov cr0, ebp
        jmp dword 0x08:(APPBASE + pm32)
bits 32
pm32:   mov bp, 0x10
        mov ds, bp
        mov es, bp
        mov fs, bp
        mov gs, bp
        mov ss, bp
        mov esp, 0x7FFF000
        mov ebp, 0x1000000
        call ebp
        mov [APPBASE + dres], eax
        mov [APPBASE + dfb], ebx
        jmp 0x18:pm16
bits 16
pm16:   mov ax, 0x20
        mov ds, ax
        mov es, ax
        mov fs, ax
        mov gs, ax
        mov ss, ax
        mov eax, cr0
        and al, 0xFE
        mov cr0, eax
        jmp 0x2000:rm16
rm16:   xor ax, ax
        mov ss, ax
        movzx esp, word [cs:rmsp]
        pop gs
        pop fs
        pop es
        pop ds
        mov al, 1
        cmp dword [dres], 0
        je .s
        xor al, al
.s:     mov [ss:0x5f2], al
        popf
        ret

doomblit:
        cmp byte [ss:0x5f2], 1
        jne .out
        pushad
        call unreal
        movzx eax, word [gw]    ; largest 4:3 box inside gw x gh
        movzx ebx, word [gh]
        imul ecx, eax, 3
        imul edx, ebx, 4
        cmp ecx, edx
        jbe .tall
        mov eax, edx
        xor edx, edx
        mov ecx, 3
        div ecx
        jmp .sized
.tall:  mov ebx, ecx
        shr ebx, 2
.sized: test eax, eax
        jz .done
        test ebx, ebx
        jz .done
        mov [bw], eax
        mov [bh_], ebx
        movzx ecx, word [gw]
        sub ecx, eax
        shr ecx, 1
        add cx, [gx]
        mov [bx0], ecx
        movzx ecx, word [gh]
        sub ecx, ebx
        shr ecx, 1
        add cx, [gy]
        mov [by0], ecx
        mov eax, 320 << 16
        xor edx, edx
        div dword [bw]
        mov [stx], eax
        mov eax, 200 << 16
        xor edx, edx
        div dword [bh_]
        mov [sty], eax
        xor ebp, ebp            ; row
.row:   cmp ebp, [bh_]
        jae .done
        mov edi, [by0]
        add edi, ebp
        cmp edi, H
        jae .done
        imul edi, edi, W
        add edi, [bx0]
        shl edi, 2
        add edi, BACK
        mov eax, [sty]
        imul eax, ebp
        shr eax, 16
        imul esi, eax, 320 * 4
        add esi, [dfb]
        mov ecx, W              ; columns, clipped at the screen edge
        sub ecx, [bx0]
        jle .done
        cmp ecx, [bw]
        jbe .w
        mov ecx, [bw]
.w:     xor edx, edx            ; 16.16 source column
.px:    mov ebx, edx
        shr ebx, 16
        mov eax, [fs:esi+ebx*4]
        mov [fs:edi], eax
        add edi, 4
        add edx, [stx]
        dec ecx
        jnz .px
        inc ebp
        jmp .row
.done:  popad
.out:   ret

; the BIOS hands every scancode to int 15h ah=4Fh: keep a copy for Doom
hookkeys:
        cmp byte [hooked], 0
        jne .r
        mov byte [hooked], 1
        xor ax, ax
        mov es, ax
        cli
        mov eax, [es:0x15*4]
        mov [old15], eax
        mov word [es:0x15*4], keyhook
        mov [es:0x15*4+2], cs
        sti
.r:     ret
keyhook:
        cmp ah, 0x4F
        jne .chain
        push bx
        movzx bx, byte [cs:kqh]
        and bx, 63
        mov [cs:kq+bx], al
        inc byte [cs:kqh]
        pop bx
.chain: jmp far [cs:old15]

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

align 8
dgdt:   dq 0, 0x00CF9A000000FFFF, 0x00CF92000000FFFF
        dq 0x00009A020000FFFF, 0x000092000000FFFF
dgdtr:  dw 39
        dd APPBASE + dgdt
ddapk:  db 16, 0
dcount: dw 0, 0, 0x3000
dlba:   dq 0
dcode:  dd 0
dwad:   dd 0
dwadlen: dd 0
dres:   dd 0
dfb:    dd 0
bw:     dd 0
bh_:    dd 0
bx0:    dd 0
by0:    dd 0
stx:    dd 0
sty:    dd 0
old15:  dd 0
hooked: db 0
rmsp:   dw 0
ax0:    dw 0
ay0:    dw 0
kqh:    db 0                    ; key queue: head, tail, 64 scancodes
kqt:    db 0
kq:     times 64 db 0
