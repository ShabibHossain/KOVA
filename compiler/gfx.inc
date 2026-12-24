; Kova's graphics and mouse runtime. Mode 13h, 320x200, drawn off screen at 0x1000:0.
gfxon:  mov ax, 0x13
        int 0x10
        mov ax, 0x1130          ; BIOS 8x8 font
        mov bh, 3
        int 0x10
        mov [font], bp
        mov [font+2], es
        xor ax, ax
        mov es, ax
        ret

flip:   push ds
        mov ax, 0x1000
        mov ds, ax
        mov ax, 0xA000
        mov es, ax
        xor si, si
        xor di, di
        mov cx, 32000
        rep movsw
        pop ds
        xor ax, ax
        mov es, ax
        sti
        hlt                     ; wait for the mouse, a key or the timer
        ret

gbox:   pusha                   ; gx gy gw gh gc, clipped to the screen
        push es
        mov ax, 0x1000
        mov es, ax
        mov al, [gc]
        mov bx, [gy]
        mov dx, [gh]
.row:   test dx, dx
        jz .done
        cmp bx, 200
        jae .done
        imul di, bx, 320
        add di, [gx]
        mov cx, [gx]
        mov si, [gw]
.px:    test si, si
        jz .next
        cmp cx, 320
        jae .next
        stosb
        inc cx
        dec si
        jmp .px
.next:  inc bx
        dec dx
        jmp .row
.done:  pop es
        popa
        ret

glabel: pop si                  ; text follows the call
        call gtext
        jmp si

gtext:  push es                 ; si = text, gx gy gc; leaves si after the 0
        mov ax, 0x1000
        mov es, ax
        mov cx, [gx]
.ch:    lodsb
        test al, al
        jz .done
        cmp cx, 312
        ja .ch
        cmp word [gy], 192
        ja .ch
        movzx bx, al
        and bl, 127
        shl bx, 3
        imul di, [gy], 320
        add di, cx
        mov dl, [gc]
        push ds
        lds bp, [font]
        add bp, bx
        mov bx, 8
.line:  mov al, [ds:bp]
        mov dh, 8
.bit:   shl al, 1
        jnc .skip
        mov [es:di], dl
.skip:  inc di
        dec dh
        jnz .bit
        add di, 312
        inc bp
        dec bx
        jnz .line
        pop ds
        add cx, 8
        jmp .ch
.done:  pop es
        ret

mouseon:
        mov ax, 0xC205
        mov bh, 3
        int 0x15
        jc .r
        xor ax, ax
        mov es, ax
        mov bx, mousecb
        mov ax, 0xC207
        int 0x15
        mov ax, 0xC200
        mov bh, 1
        int 0x15
.r:     ret

mouseoff:
        mov ax, 0xC200
        mov bh, 0
        int 0x15
        ret

mousecb:                        ; called by the BIOS on every movement
        push bp
        mov bp, sp
        push ax
        push bx
        mov bl, [bp+12]
        mov al, bl
        and ax, 1
        mov [cs:mb], ax
        mov al, [bp+10]
        mov ah, 0
        test bl, 0x10
        jz .x
        mov ah, 0xFF
.x:     add ax, [cs:mx]
        jns .x1
        xor ax, ax
.x1:    cmp ax, 319
        jle .x2
        mov ax, 319
.x2:    mov [cs:mx], ax
        mov al, [bp+8]
        mov ah, 0
        test bl, 0x20
        jz .y
        mov ah, 0xFF
.y:     neg ax
        add ax, [cs:my]
        jns .y1
        xor ax, ax
.y1:    cmp ax, 199
        jle .y2
        mov ax, 199
.y2:    mov [cs:my], ax
        pop bx
        pop ax
        pop bp
        retf

gx dw 0
gy dw 0
gw dw 0
gh dw 0
gc dw 0
mx dw 160
my dw 100
mb dw 0
font dd 0
