; Kova's graphics and mouse runtime. 1360x680, 32-bit colour, 60 fps.
; Drawn off screen at 1 MB, then copied to the video card (unreal mode).
BACK equ 0x100000
W equ 1360
H equ 680
gfxon:  mov ax, 0x4F01          ; mode info to 0:0x1000 (for the framebuffer address)
        mov cx, 0x105
        xor bx, bx
        mov es, bx
        mov di, 0x1000
        int 0x10
        mov eax, [es:0x1028]
        mov [lfb], eax
        mov ax, 0x4F02
        mov bx, 0x4105
        int 0x10
        mov bx, 4
        xor ax, ax
        call vbe
        mov bx, 1
        mov ax, W
        call vbe
        mov bx, 2
        mov ax, H
        call vbe
        mov bx, 3
        mov ax, 32
        call vbe
        mov bx, 4
        mov ax, 0x41
        call vbe
        mov ax, 0x1130          ; BIOS 8x16 font
        mov bh, 6
        int 0x10
        mov [font], bp
        mov [font+2], es
        in al, 0x92             ; A20 on
        or al, 2
        and al, 0xFE
        out 0x92, al
        mov bx, 19886           ; timer at 60 Hz
        call pit
        xor ax, ax
        mov es, ax
        ret

gfxoff: xor bx, bx              ; normal timer, text mode
        call pit
        mov ax, 3
        int 0x10
        ret

pit:    mov al, 0x36
        out 0x43, al
        mov al, bl
        out 0x40, al
        mov al, bh
        out 0x40, al
        ret

vbe:    mov dx, 0x1CE
        xchg ax, bx
        out dx, ax
        inc dx
        mov ax, bx
        out dx, ax
        ret

unreal: push eax                ; give es and fs a 4 GB limit, base 0
        push bx
        xor eax, eax            ; the table's real address depends on our segment
        mov ax, cs
        shl eax, 4
        add eax, gdt
        mov [gdtr+2], eax
        cli
        lgdt [gdtr]
        mov eax, cr0
        or al, 1
        mov cr0, eax
        jmp $+2
        mov bx, 8
        mov es, bx
        mov fs, bx
        and al, 0xFE
        mov cr0, eax
        jmp $+2
        xor bx, bx
        mov es, bx
        mov fs, bx
        sti
        pop bx
        pop eax
        ret
gdt:    dq 0, 0x00CF92000000FFFF
gdtr:   dw 15
        dd gdt

flip:   pushad
        call unreal
        cld
        mov esi, BACK
        mov edi, [lfb]
        mov ecx, W*H
        cmp byte [ss:0x5f3], 0
        jne .dim
        a32 fs rep movsd
        jmp .shown
.dim:   mov eax, [fs:esi]
        call dimpx
        mov [fs:edi], eax
        add esi, 4
        add edi, 4
        dec ecx
        jnz .dim
.shown:
        call drawcur
framewait:
.w:     mov ax, [ss:0x46c]         ; wait for the next frame tick
        cmp ax, [last]
        jne .go
        sti
        hlt
        jmp .w
.go:    mov [last], ax
        popad
        ret

cursor: pushad                  ; move the pointer without redrawing the screen
        call unreal
        mov bp, 20              ; put back what was under the old one
        movzx ebx, word [oldy]
.r:     cmp ebx, H
        jae .new
        imul edi, ebx, W
        movzx eax, word [oldx]
        add edi, eax
        mov cx, W
        sub cx, ax
        cmp cx, 16
        jbe .c
        mov cx, 16
.c:     shl edi, 2
        mov esi, [lfb]
.p:     mov eax, [fs:BACK+edi]
        cmp byte [ss:0x5f3], 0
        je .np
        call dimpx
.np:
        mov [fs:esi+edi], eax
        add edi, 4
        dec cx
        jnz .p
        inc ebx
        dec bp
        jnz .r
.new:   call drawcur
        popad
        jmp framewait_entry

drawcur: cmp byte [grabbed], 0
        jne .hide
        mov ax, [mx]           ; arrow sprite: 1 = black edge, 2 = white fill
        mov [oldx], ax
        mov ax, [my]
        mov [oldy], ax
        mov si, curtab
        xor dx, dx              ; row
.r:     movzx edi, word [oldy]
        movzx eax, dx
        add edi, eax
        cmp edi, H
        jae .done
        imul edi, edi, W
        movzx eax, word [oldx]
        add edi, eax
        shl edi, 2
        add edi, [lfb]
        xor cx, cx              ; column
.p:     lodsb
        test al, al
        jz .n
        mov bx, [oldx]
        add bx, cx
        cmp bx, W
        jae .n
        mov ebx, 0xFFFFFF
        cmp al, 1
        jne .put
        xor ebx, ebx
.put:   mov [fs:edi], ebx
.n:     add edi, 4
        inc cx
        cmp cx, 12
        jb .p
        inc dx
        cmp dx, 19
        jb .r
.done:  ret
.hide:  mov word [oldy], H
        ret
curtab:
        db 1,0,0,0,0,0,0,0,0,0,0,0
        db 1,1,0,0,0,0,0,0,0,0,0,0
        db 1,2,1,0,0,0,0,0,0,0,0,0
        db 1,2,2,1,0,0,0,0,0,0,0,0
        db 1,2,2,2,1,0,0,0,0,0,0,0
        db 1,2,2,2,2,1,0,0,0,0,0,0
        db 1,2,2,2,2,2,1,0,0,0,0,0
        db 1,2,2,2,2,2,2,1,0,0,0,0
        db 1,2,2,2,2,2,2,2,1,0,0,0
        db 1,2,2,2,2,2,2,2,2,1,0,0
        db 1,2,2,2,2,2,2,2,2,2,1,0
        db 1,2,2,2,2,2,2,1,1,1,1,1
        db 1,2,2,1,2,2,2,1,0,0,0,0
        db 1,2,2,1,0,1,2,2,2,1,0,0
        db 1,2,1,0,0,1,2,2,2,1,0,0
        db 1,1,0,0,0,0,1,2,2,1,0,0
        db 1,0,0,0,0,0,1,2,2,1,0,0
        db 0,0,0,0,0,0,1,2,2,1,0,0
        db 0,0,0,0,0,0,0,1,1,0,0,0

framewait_entry:
        pushad
        jmp framewait

pack:   movzx eax, byte [cr]
        shl eax, 8
        mov al, [cg]
        shl eax, 8
        mov al, [cb]
        ret
ink:    call pack
        mov [col1], eax
        mov [col2], eax
        ret
ink2:   call pack
        mov [col2], eax
        ret

; shape: gx gy gw gh, corner radius gr, opacity ga. Gradient col1 (top) to col2.
shape:  pushad
        call unreal
        cld
        mov word [row], 0
.row:   mov bx, [row]
        cmp bx, [gh]
        jae .done
        movzx edi, word [gy]
        movzx eax, bx
        add edi, eax
        cmp edi, H
        jae .next
        mov eax, [col1]         ; colour of this row
        cmp eax, [col2]
        je .flat
        xor esi, esi            ; shift 0, 8, 16
        mov dword [mix], 0
.ch:    mov ecx, esi
        mov eax, [col2]
        shr eax, cl
        and eax, 255
        mov edx, [col1]
        shr edx, cl
        and edx, 255
        sub eax, edx
        movzx edx, word [row]
        imul eax, edx
        cdq
        movzx ebp, word [gh]
        idiv ebp
        mov edx, [col1]
        shr edx, cl
        and edx, 255
        add eax, edx
        shl eax, cl
        or [mix], eax
        add esi, 8
        cmp esi, 24
        jb .ch
        mov eax, [mix]
.flat:  mov [mix], eax
        xor ebp, ebp            ; inset for rounded corners
        movzx eax, word [gr]
        test eax, eax
        jz .span
        movzx ebx, word [row]
        mov edx, eax
        sub edx, ebx            ; d = r - row (top corners)
        jg .round
        movzx edx, word [gh]
        sub edx, eax
        neg edx
        add edx, ebx
        inc edx                 ; d = row - (h - r) + 1 (bottom corners)
        jle .span
.round: mov ecx, eax
        imul ecx, ecx
        imul edx, edx
        sub ecx, edx
        jns .sq
        xor ecx, ecx
.sq:    xor edx, edx            ; edx = isqrt(ecx)
.sq1:   inc edx
        mov esi, edx
        imul esi, esi
        cmp esi, ecx
        jbe .sq1
        dec edx
        mov ebp, eax
        sub ebp, edx
.span:  movzx esi, word [gx]
        add esi, ebp
        movzx ecx, word [gw]
        shl ebp, 1
        sub ecx, ebp
        jle .next
        cmp esi, W
        jae .next
        mov eax, W
        sub eax, esi
        cmp ecx, eax
        jle .fit
        mov ecx, eax
.fit:   imul edi, edi, W
        add edi, esi
        shl edi, 2
        add edi, BACK
        cmp word [ga], 255
        jb .blend
        mov eax, [mix]
        a32 rep stosd
        jmp .next
.blend: movzx ebp, word [ga]    ; src * a + dst * (256 - a)
        mov ebx, 256
        sub ebx, ebp
        mov eax, [mix]
        and eax, 0xFF00FF
        imul eax, ebp
        mov [srb], eax
        mov eax, [mix]
        and eax, 0x00FF00
        imul eax, ebp
        mov [sg], eax
.px:    mov eax, [fs:edi]
        mov edx, eax
        and eax, 0xFF00FF
        and edx, 0x00FF00
        imul eax, ebx
        imul edx, ebx
        add eax, [srb]
        add edx, [sg]
        and eax, 0xFF00FF00
        and edx, 0x00FF0000
        or eax, edx
        shr eax, 8
        mov [fs:edi], eax
        add edi, 4
        dec ecx
        jnz .px
.next:  inc word [row]
        jmp .row
.done:  popad
        ret

glabel: pop si
        call gtext
        jmp si

gtext:  call unreal             ; BIBI OS pixel font, drawn 2x
        cld
        mov cx, [gx]
.ch:    lodsb
        test al, al
        jz .done
        movzx bx, al
        sub bx, 32
        cmp bx, 95
        jae .ch
        cmp cx, W-12
        ja .ch
        cmp word [gy], H-18
        ja .ch
        imul bx, bx, 10
        add bx, bfont
        movzx edi, word [gy]
        imul edi, edi, W
        movzx eax, cx
        add edi, eax
        shl edi, 2
        add edi, BACK
        movzx ax, byte [bx]
        inc ax
        shl ax, 1
        add cx, ax
        mov edx, [col1]
        mov bp, 9
.row:   inc bx
        mov al, [bx]
        mov ah, 5
.bit:   shl al, 1
        jnc .skip
        mov [fs:edi], edx
        mov [fs:edi+4], edx
        mov [fs:edi+W*4], edx
        mov [fs:edi+W*4+4], edx
.skip:  add edi, 8
        dec ah
        jnz .bit
        add edi, W*8-40
        dec bp
        jnz .row
        jmp .ch
.done:  ret
%include 'compiler/font.inc'

gbios:  call unreal             ; si = text at gx gy in col1; leaves si after the 0
        cld
        mov cx, [gx]
.ch:    lodsb
        test al, al
        jz .done
        cmp cx, W-8
        ja .ch
        cmp word [gy], H-16
        ja .ch
        movzx bx, al
        shl bx, 4
        movzx edi, word [gy]
        imul edi, edi, W
        movzx eax, cx
        add edi, eax
        shl edi, 2
        add edi, BACK
        push ds
        mov edx, [col1]
        lds bp, [font]
        add bp, bx
        mov bx, 16
.line:  mov al, [ds:bp]
        mov ah, 8
.bit:   shl al, 1
        jnc .skip
        mov [fs:edi], edx
.skip:  add edi, 4
        dec ah
        jnz .bit
        add edi, (W-8)*4
        inc bp
        dec bx
        jnz .line
        pop ds
        add cx, 8
        jmp .ch
.done:  ret

dimpx:  push ebx                ; eax darkened by [0:0x5f3] quarters
        push cx
        mov ebx, eax
        shr ebx, 2
        and ebx, 0x3f3f3f
        mov cl, [ss:0x5f3]
.l:     sub eax, ebx
        dec cl
        jnz .l
        pop cx
        pop ebx
        ret

mscale: push ds                 ; ax = ax * speed/4, remainder kept in [cs:si]
        push bx
        xor bx, bx
        mov ds, bx
        mov bl, [0x5f4]
        test bl, bl
        jnz .s
        mov bl, 4
.s:     imul ax, bx
        add ax, [cs:si]
        mov bx, ax
        and bx, 3
        mov [cs:si], bx
        sar ax, 2
        pop bx
        pop ds
        ret

mouseon:
        mov ax, 0xC205
        mov bh, 3
        int 0x15
        jc .r
        push cs
        pop es
        mov bx, mousecb
        mov ax, 0xC207
        int 0x15
        mov ax, 0xC200
        mov bh, 1
        int 0x15
.r:     xor ax, ax
        mov es, ax
        ret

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
        push si
        mov bl, [bp+12]
        mov al, bl
        and ax, 3              ; left and right buttons
        mov [cs:mb], ax
        mov al, [bp+10]
        mov ah, 0
        test bl, 0x10
        jz .x
        mov ah, 0xFF
.x:     mov si, remx
        call mscale
        add [cs:mdx], ax
        add ax, [cs:mx]
        jns .x1
        xor ax, ax
.x1:    cmp ax, W-1
        jle .x2
        mov ax, W-1
.x2:    mov [cs:mx], ax
        mov al, [bp+8]
        mov ah, 0
        test bl, 0x20
        jz .y
        mov ah, 0xFF
.y:     mov si, remy
        call mscale
        neg ax
        add ax, [cs:my]
        jns .y1
        xor ax, ax
.y1:    cmp ax, H-1
        jle .y2
        mov ax, H-1
.y2:    mov [cs:my], ax
        pop si
        pop bx
        pop ax
        pop bp
        retf

; files: 8 slots of 2 KB from sector 1024.  fread<slot address>
fread:  mov ah, 0x42
        jmp fio
fwrite: mov ax, 0x4300
fio:    push ax
        mov ax, [gx]
        mov word [fdap+2], 4
        cmp ax, 8
        jb .full
        mov word [fdap+2], 1          ; slot 8 is the file directory
.full:  shl ax, 2
        add ax, 1024
        mov [fdap+8], ax
        mov ax, [gy]
        mov [fdap+4], ax
        pop ax
        mov si, fdap
        mov dl, [ss:0x5f0]
        int 0x13
        ret
fdap:   db 16, 0
        dw 4, 0, 0
        dq 0
glyph:  mov al, [gch]
        mov [one], al
        mov si, one
        jmp gbios
scankey: mov ah, 1
        int 0x16
        jz .n
        xor ah, ah
        int 0x16
        ret
.n:     xor ax, ax
        ret
one:    db 0, 0
gch:    dw 0
oldx dw 0
oldy dw 0
gx dw 0
gy dw 0
gw dw 0
gh dw 0
gr dw 0
ga dw 0
cr dw 0
cg dw 0
cb dw 0
row dw 0
last dw 0
col1 dd 0
col2 dd 0
mix dd 0
srb dd 0
sg dd 0
mx dw W/2
my dw H/2
mb dw 0
mdx dw 0
remx dw 0
remy dw 0
grabbed db 0
font dd 0
lfb dd 0
%include 'compiler/run.inc'
%include 'compiler/doom.inc'
