; Kova's graphics and mouse runtime. 1360x680, 256 colours.
; Drawn off screen at 1 MB, then copied to the video card (unreal mode).
BACK equ 0x100000
W equ 1360               ; fits a 1366x768 screen with its taskbar
H equ 680
gfxon:  mov ax, 0x4F01          ; mode info to 0:0x1000
        mov cx, 0x105
        xor bx, bx
        mov es, bx
        mov di, 0x1000
        int 0x10
        mov eax, [0x1028]
        mov [lfb], eax
        mov ax, 0x4F02
        mov bx, 0x4105
        int 0x10
        mov bx, 4               ; Bochs/QEMU display registers: custom size
        xor ax, ax
        call vbe
        mov bx, 1
        mov ax, W
        call vbe
        mov bx, 2
        mov ax, H
        call vbe
        mov bx, 3
        mov ax, 8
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
        xor ax, ax
        mov es, ax
        ret

vbe:    mov dx, 0x1CE           ; register bx = ax
        xchg ax, bx
        out dx, ax
        inc dx
        mov ax, bx
        out dx, ax
        ret

unreal: push eax                ; give fs a 4 GB limit
        push bx
        cli
        lgdt [gdtr]
        mov eax, cr0
        or al, 1
        mov cr0, eax
        jmp $+2
        mov bx, 8
        mov fs, bx
        and al, 0xFE
        mov cr0, eax
        jmp $+2
        sti
        pop bx
        pop eax
        ret
gdt:    dq 0, 0x00CF92000000FFFF
gdtr:   dw 15
        dd gdt

flip:   call unreal
        mov esi, BACK
        mov edi, [lfb]
        mov ecx, W*H/4
.c:     mov eax, [fs:esi]
        mov [fs:edi], eax
        add esi, 4
        add edi, 4
        dec ecx
        jnz .c
        sti
        hlt
        ret

gbox:   pushad                  ; gx gy gw gh gc, clipped
        call unreal
        movzx ebx, word [gy]
        movzx edx, word [gh]
        movzx esi, word [gx]
        movzx ebp, word [gw]
        cmp esi, W
        jae .done
        mov eax, W
        sub eax, esi
        cmp ebp, eax
        jbe .w
        mov ebp, eax
.w:     test ebp, ebp
        jz .done
        mov al, [gc]
.row:   test edx, edx
        jz .done
        cmp ebx, H
        jae .done
        mov edi, ebx
        imul edi, edi, W
        add edi, esi
        add edi, BACK
        mov ecx, ebp
.px:    mov [fs:edi], al
        inc edi
        dec ecx
        jnz .px
        inc ebx
        dec edx
        jmp .row
.done:  popad
        ret

glabel: pop si
        call gtext
        jmp si

gtext:  call unreal             ; si = text, gx gy gc; leaves si after the 0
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
        add edi, BACK
        mov dl, [gc]
        push ds
        lds bp, [font]
        add bp, bx
        mov bx, 16
.line:  mov al, [ds:bp]
        mov dh, 8
.bit:   shl al, 1
        jnc .skip
        mov [fs:edi], dl
.skip:  inc edi
        dec dh
        jnz .bit
        add edi, W-8
        inc bp
        dec bx
        jnz .line
        pop ds
        add cx, 8
        jmp .ch
.done:  ret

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
.x1:    cmp ax, W-1
        jle .x2
        mov ax, W-1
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
.y1:    cmp ax, H-1
        jle .y2
        mov ax, H-1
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
mx dw W/2
my dw H/2
mb dw 0
font dd 0
lfb dd 0
