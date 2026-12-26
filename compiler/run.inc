; exec<src out> : run a small subset of Kova from memory, text output goes to 'out'
; show, numbers, math, if/else/end, spin/keep/forever/stop, comments
%macro KW 1
        mov bp, %1
        call kw
%endmacro
exec:   pushad
        push es
        xor ax, ax
        mov es, ax
        mov si, [gx]
        mov di, [gy]
        mov byte [es:di], 0
        mov ax, di
        add ax, 1900
        mov [xend], ax
        mov word [xnv], 0
        mov word [xdp], 0
        mov word [xline], 1
        mov word [xsteps], 60000
        mov [xsp], sp
.line:  call xsp_
        mov al, [es:si]
        test al, al
        jz .eof
        cmp al, 10
        je .nl
        cmp al, 13
        je .nl
        cmp al, '/'
        je .rest
        dec word [xsteps]
        jz xlimit
        KW k_show
        jnc .show
        KW k_if
        jnc .if
        KW k_spin
        jnc .spin
        KW k_keep
        jnc .keep
        KW k_forever
        jnc .forever
        KW k_else
        jnc .else
        KW k_end
        jnc .end
        KW k_stop
        jnc .stop
        call xname                      ; name-term [op term]...
        push word [xnew]                ; the right side may look up other names
        push bx
        mov al, '-'
        call xexpect
        call xterm
.op:    mov dl, [es:si]
        cmp dl, '-'
        je .more
        cmp dl, '+'
        je .more
        cmp dl, '\'
        je .more
        cmp dl, '*'
        jne .store
.more:  inc si
        push ax
        push dx
        call xterm
        mov cx, ax
        pop dx
        pop ax
        cmp dl, '-'
        jne .m1
        add ax, cx
        jmp .op
.m1:    cmp dl, '+'
        jne .m2
        sub ax, cx
        jmp .op
.m2:    cmp dl, '\'
        jne .m3
        mul cx
        jmp .op
.m3:    test cx, cx
        jz xerr
        xor dx, dx
        div cx
        jmp .op
.store: pop bx                          ; bx = variable slot (made by xname)
        pop cx
        mov [bx+8], ax
        jcxz .stmt
        inc word [xnv]
        jmp .stmt
.show:  call xsp_
        cmp byte [es:si], '!'
        jne .var
        inc si
.chr:   mov al, [es:si]
        test al, al
        jz xerr
        cmp al, 10
        je xerr
        cmp al, '\'
        jne .q
        cmp byte [es:si+1], '!'
        jne .put
        inc si
        mov al, '!'
        jmp .put
.q:     cmp al, '!'
        je .endq
.put:   call xput
        inc si
        jmp .chr
.endq:  inc si
        jmp .join
.var:   call xterm
        call xnum
.join:  call xsp_
        cmp byte [es:si], '~'
        jne .close
        inc si
        jmp .show
.close: mov al, '>'
        call xexpect
        mov al, 10
        call xput
.stmt:  call xsp_
        mov al, [es:si]
        test al, al
        jz .eof
        cmp al, 10
        je .nl
        cmp al, 13
        je .nl
        cmp al, '/'
        jne xerr
.rest:  call xeol
        jmp .line
.nl:    inc si
        cmp al, 10
        jne .line
        inc word [xline]
        jmp .line
.if:    call xcond
        test al, al
        jz .iffalse
        mov al, 1
        call xpush
        jmp .stmt
.iffalse:
        mov dh, 1
        call xskip
        jnc .stmt
        mov al, 1                       ; landed on else: run that part
        call xpush
        jmp .stmt
.else:  mov al, 1
        call xtop
        dec word [xdp]
        mov dh, 0
        call xskip
        jmp .stmt
.end:   mov al, 1
        call xtop
        dec word [xdp]
        jmp .stmt
.spin:  call xterm
        mov cx, ax
        mov al, '>'
        call xexpect
        test cx, cx
        jz .noloop
        dec cx
        mov al, 2
        call xeol
        call xpush                      ; remembers the start of the body
        jmp .line
.keep:  push si
        call xcond
        pop dx
        test al, al
        jz .noloop
        push si
        mov si, dx                      ; remember the condition
        mov al, 3
        call xpush
        pop si
        jmp .stmt
.forever:
        call xeol
        mov al, 4
        call xpush
        jmp .line
.noloop:
        mov dh, 0
        call xskip
        jmp .stmt
.stop:  mov bx, [xdp]
        test bx, bx
        jz xerr
        dec bx
        shl bx, 3
        add bx, xstack
        cmp byte [bx], 2
        jne .k
        cmp word [bx+4], 0
        je .pop
        dec word [bx+4]
        jmp .again
.k:     cmp byte [bx], 4
        je .again
        cmp byte [bx], 3
        jne xerr
        push si
        push word [xline]
        mov si, [bx+2]
        mov ax, [bx+6]
        mov [xline], ax
        push bx
        call xcond
        pop bx
        test al, al
        jz .done
        add sp, 4
        call xeol
        jmp .line
.done:  pop word [xline]
        pop si
.pop:   dec word [xdp]
        jmp .stmt
.again: mov si, [bx+2]
        mov ax, [bx+6]
        mov [xline], ax
        jmp .line
.eof:   cmp word [xdp], 0
        jne xerr
xquit:  mov sp, [xsp]
        pop es
        popad
        ret
xlimit: mov bp, m_limit
        call xstr
        jmp xquit
xerr:   mov bp, m_err
        call xstr
        mov ax, [xline]
        call xnum
        jmp xquit

xput:   cmp di, [xend]
        jae .r
        mov [es:di], al
        inc di
        mov byte [es:di], 0
.r:     ret
xstr:   mov word [xend], 0xFFFF         ; messages always fit
.l:     mov al, [ds:bp]
        inc bp
        test al, al
        jz .r
        call xput
        jmp .l
.r:     ret
xnum:   mov bx, 10
        xor cx, cx
.d:     xor dx, dx
        div bx
        push dx
        inc cx
        test ax, ax
        jnz .d
.o:     pop ax
        add al, '0'
        call xput
        loop .o
        ret
xsp_:   cmp byte [es:si], ' '
        je .y
        cmp byte [es:si], 9
        jne .r
.y:     inc si
        jmp xsp_
.r:     ret
xeol:   mov dl, [es:si]                 ; go to the next line
        test dl, dl
        jz .r
        inc si
        cmp dl, 10
        jne xeol
        inc word [xline]
.r:     ret
xexpect:
        cmp [es:si], al
        jne xerr
        inc si
        ret
kw:     push si                         ; match the word at ds:bp ; CF=1 if not
.l:     mov al, [ds:bp]
        test al, al
        jz .end
        cmp al, [es:si]
        jne .no
        inc si
        inc bp
        jmp .l
.end:   mov al, [ds:bp-1]
        cmp al, '<'
        je .yes
        cmp al, '>'
        je .yes
        mov al, [es:si]                 ; a bare word must end here
        cmp al, ' '
        ja .slash
        jmp .yes
.slash: cmp al, '/'
        jne .no
.yes:   add sp, 2
        clc
        ret
.no:    pop si
        stc
        ret
; skip to the matching end/stop (or else, if dh=1: CF=1)
xskip:  xor cx, cx
.l:     call xeol
        call xsp_
        cmp byte [es:si], 0
        je xerr
        KW k_if
        jnc .in
        KW k_spin
        jnc .in
        KW k_keep
        jnc .in
        KW k_forever
        jnc .in
        KW k_end
        jnc .out
        KW k_stop
        jnc .out
        test cx, cx
        jnz .l
        test dh, dh
        jz .l
        KW k_else
        jc .l
        stc
        ret
.in:    inc cx
        jmp .l
.out:   jcxz .found
        dec cx
        jmp .l
.found: clc
        ret
xpush:  mov bx, [xdp]                   ; al=kind si=position cx=count
        cmp bx, 16
        jae xerr
        inc word [xdp]
        shl bx, 3
        add bx, xstack
        mov [bx], al
        mov [bx+2], si
        mov [bx+4], cx
        mov ax, [xline]
        mov [bx+6], ax
        ret
xtop:   mov bx, [xdp]
        test bx, bx
        jz xerr
        dec bx
        shl bx, 3
        cmp [xstack+bx], al
        jne xerr
        ret
; read a name -> bx = its slot (the next free one if new)
xname:  xor ax, ax
        mov [xbuf], ax
        mov [xbuf+2], ax
        mov [xbuf+4], ax
        mov [xbuf+6], ax
        xor bx, bx
.c:     mov al, [es:si]
        cmp al, '_'
        je .ok
        mov ah, al
        or ah, 32
        sub ah, 'a'
        cmp ah, 26
        jb .ok
        test bx, bx
        jz .end
        cmp al, '0'
        jb .end
        cmp al, '9'
        ja .end
.ok:    cmp bx, 8
        jae xerr
        mov [xbuf+bx], al
        inc bx
        inc si
        jmp .c
.end:   test bx, bx
        jz xerr
        mov bx, xvars
        mov cx, [xnv]
.f:     jcxz .new
        mov eax, [xbuf]
        cmp eax, [bx]
        jne .n
        mov eax, [xbuf+4]
        cmp eax, [bx+4]
        je .got
.n:     add bx, 10
        dec cx
        jmp .f
.new:   cmp word [xnv], 32
        jae xerr
        mov eax, [xbuf]
        mov [bx], eax
        mov eax, [xbuf+4]
        mov [bx+4], eax
        mov [xnew], bx
        ret
.got:   mov word [xnew], 0
        ret
xterm:  cmp byte [es:si], '?'
        jne .v
        inc si
        xor ax, ax
        mov cx, 10
.d:     movzx bx, byte [es:si]
        sub bx, '0'
        cmp bx, 9
        ja .e
        mul cx
        add ax, bx
        inc si
        jmp .d
.e:     push ax
        mov al, '?'
        call xexpect
        pop ax
        ret
.v:     call xname
        cmp word [xnew], 0
        jne xerr                        ; never set
        mov ax, [bx+8]
        ret
xcond:  call xterm
        push ax
        mov dl, [es:si]
        inc si
        xor dh, dh
        cmp dl, '}'
        je .dot
        cmp dl, '{'
        jne .r
.dot:   cmp byte [es:si], '.'
        jne .r
        inc si
        mov dh, 1
.r:     push dx
        call xterm
        mov cx, ax
        pop dx
        mov al, '>'
        call xexpect
        pop bx
        cmp dl, '.'
        je .eq
        cmp dl, ','
        je .ne
        cmp dl, '}'
        je .gt
        cmp dl, '{'
        jne xerr
        test dh, dh
        jnz .le
        cmp bx, cx
        setb al
        ret
.le:    cmp bx, cx
        setbe al
        ret
.eq:    cmp bx, cx
        sete al
        ret
.ne:    cmp bx, cx
        setne al
        ret
.gt:    test dh, dh
        jnz .ge
        cmp bx, cx
        seta al
        ret
.ge:    cmp bx, cx
        setae al
        ret
k_show: db 'show<',0
k_if:   db 'if<',0
k_spin: db 'spin<',0
k_keep: db 'keep<',0
k_forever: db 'forever>',0
k_else: db 'else',0
k_end:  db 'end',0
k_stop: db 'stop',0
m_err:  db 'error on line ',0
m_limit: db 10,'stopped: ran too long',0
xend:   dw 0
xnv:    dw 0
xnew:   dw 0
xdp:    dw 0
xline:  dw 0
xsteps: dw 0
xsp:    dw 0
xbuf:   times 8 db 0
xstack: times 16*8 db 0
xvars:  times 32*10 db 0
