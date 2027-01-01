; kovac - the Kova compiler. Reads .kva on stdin, writes NASM boot sector code.
default rel
global _start

%macro say 1+
section .data
%%s: db %1
%%e:
section .text
    lea rsi, [%%s]
    mov edx, %%e-%%s
    call write
%endmacro

%macro garg 1
    call skipsp
    say "mov ax, "
    call term
    say 10,"mov [",%1,"], ax",10
%endmacro

section .bss
buf  resb 65536
num  resb 16
vptr resq 256           ; variable names (pointer into buf)
vlen resq 256           ; and their lengths
vtype resb 256          ; 0 number, 1 text
lcount resq 1
appmode resb 1          ; 1 = build a .kvex app (--app)
depth  resq 1           ; open blocks
nlabel resq 1
bstack resq 64          ; label id per open block
pcount resq 1           ; parameters / arguments being counted
nfn    resq 1           ; defined functions
fptr   resq 256
flen   resq 256
fargs  resq 256
ncall  resq 1           ; calls, checked once everything is read
cptr   resq 2048
clen   resq 2048
cargs  resq 2048
cline  resq 2048
bkind  resb 64          ; 0 if, 1 else, 2 spin, 3 keep, 4 forever, 5 forge, 6 burn

section .text
_start:
    cmp qword [rsp], 1
    setg byte [appmode]
    xor r12, r12
    xor r14, r14        ; variable count
read:
    xor eax, eax
    xor edi, edi
    lea rsi, [buf]
    add rsi, r12
    mov edx, 65535
    sub rdx, r12
    jz toobig
    syscall
    test rax, rax
    jle ready
    add r12, rax
    jmp read
ready:
    cmp byte [appmode], 0
    je .boot
    say "bits 16",10,"org 0",10,"db 'KVEX'",10,"mov ax, cs",10,"mov ds, ax",10,"mov [appsp], sp",10,"cld",10
    jmp .body
.boot:
    say "bits 16",10,"org 0x7c00",10,"xor ax, ax",10,"mov ds, ax",10,"mov ss, ax",10,"mov sp, 0x7c00",10,"cld",10,"mov [0x5f0], dl",10
    ; the BIOS loads only this sector, so load the next 64 (32 KiB) ourselves
    say "mov si, dap",10,"mov ah, 0x42",10,"int 0x13",10,"jc diskfail",10,"jmp main",10
    say "diskfail: mov ax, 0x0e45",10,"int 0x10",10,"hlt",10,"jmp diskfail",10
    say "dap: db 16, 0",10,"dw 64, 0x7e00, 0",10,"dq 1",10
    say "times 510-($-$$) db 0",10,"dw 0xaa55",10,"main:",10
.body:
    lea rbx, [buf]

; ---- one line of Kova ----
line:
    mov r13, rbx
    mov al, [rbx]
    test al, al
    jz done
    cmp al, ' '
    je indent
    cmp al, 9
    je indent
    cmp al, 10
    je skip
    cmp al, 13
    je skip
    cmp al, '/'
    je skip
    cmp word [rbx], "if"
    jne .k1
    cmp byte [rbx+2], '<'
    je do_if
.k1:
    cmp word [rbx], "en"
    jne .k2
    cmp byte [rbx+2], 'd'
    jne .k2
    mov al, [rbx+3]
    call isend
    je do_end
.k2:
    mov al, [rbx+4]
    cmp dword [rbx], "else"
    jne .k3
    call isend
    je do_else
.k3:
    cmp dword [rbx], "stop"
    jne .k4
    call isend
    je do_stop
.k4:
    cmp dword [rbx], "seal"
    jne .k5
    call isend
    je do_seal
.k5:
    cmp word [rbx], "as"
    jne .k5b
    cmp byte [rbx+2], 'h'
    jne .k5b
    mov al, [rbx+3]
    call isend
    je do_ash
    mov al, [rbx+4]
.k5b:
    cmp al, '<'
    jne .k6
    cmp dword [rbx], "burn"
    je do_burn
    cmp dword [rbx], "poke"
    je do_poke
    cmp dword [rbx], "spin"
    je do_spin
    cmp dword [rbx], "keep"
    je do_keep
    cmp dword [rbx], "take"
    je do_take
.k6:
    cmp dword [rbx], "forg"
    jne .k7
    cmp word [rbx+4], "e<"
    je do_forge
.k7:
    cmp dword [rbx], "gran"
    jne .k8
    cmp word [rbx+4], "t<"
    je do_grant
.k8:
    mov rax, "forever>"
    cmp [rbx], rax
    je do_forever
    cmp dword [rbx], "wipe"
    jne .k9
    cmp byte [rbx+4], '>'
    jne .k9
    add rbx, 5
    say "mov ax, 3",10,"int 0x10",10
    jmp endline
.k9:
    cmp dword [rbx], "apps"
    jne .k10
    cmp byte [rbx+4], '>'
    jne .k10
    add rbx, 5
    say "call listapps",10
    jmp endline
.k10:
    cmp dword [rbx], "nap<"
    jne .k11
    add rbx, 4
    say "mov ax, "
    call term
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say 10,"call nap",10
    jmp endline
.k11:
    cmp dword [rbx], "off>"
    jne .k12
    add rbx, 4
    say "mov dx, 0x604",10,"mov ax, 0x2000",10,"out dx, ax",10
    jmp endline
.k12:
    cmp dword [rbx], "outt"
    jne .k13
    cmp word [rbx+4], "a>"
    jne .k13
    add rbx, 6
    say "mov dx, 0x3F8",10,"mov al, 6",10,"out dx, al",10
    jmp endline
.k13:
    cmp dword [rbx], "curs"
    jne .c1
    cmp word [rbx+4], "or"
    jne .c1
    cmp byte [rbx+6], '>'
    jne .c1
    add rbx, 7
    say "call cursor",10
    jmp endline
.c1:
    cmp dword [rbx], "frea"
    jne .e0
    cmp byte [rbx+5], '<'
    jne .e0
    add rbx, 6
    garg "gx"
    garg "gy"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "call fread",10
    jmp endline
.e0:
    cmp dword [rbx], "fwri"
    jne .e1
    cmp byte [rbx+6], '<'
    jne .e1
    add rbx, 7
    garg "gx"
    garg "gy"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "call fwrite",10
    jmp endline
.e1:
    cmp dword [rbx], "exec"
    jne .e1b
    cmp byte [rbx+4], '<'
    jne .e1b
    add rbx, 5
    garg "gx"
    garg "gy"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "call exec",10
    jmp endline
.e1b:
    cmp dword [rbx], "glyp"
    jne .e2
    cmp byte [rbx+5], '<'
    jne .e2
    add rbx, 6
    garg "gx"
    garg "gy"
    garg "gch"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "call glyph",10
    jmp endline
.e2:
    mov rax, "mouseoff"
    cmp [rbx], rax
    jne .g1
    cmp byte [rbx+8], '>'
    jne .g1
    add rbx, 9
    say "call mouseoff",10
    jmp endline
.g1:
    cmp dword [rbx], "mous"
    jne .g2
    cmp word [rbx+4], "e>"
    jne .g2
    add rbx, 6
    say "call mouseon",10
    jmp endline
.g2:
    cmp dword [rbx], "gfx>"
    jne .g3
    add rbx, 4
    say "call gfxon",10
    jmp endline
.g3:
    cmp dword [rbx], "doom"
    jne .g3b
    cmp byte [rbx+4], '>'
    jne .dr
    add rbx, 5
    say "call doomload",10
    jmp endline
.dr:
    cmp dword [rbx+4], "run<"
    jne .dd
    add rbx, 8
    garg "gx"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "call doomrun",10
    jmp endline
.dd:
    cmp dword [rbx+4], "draw"
    jne .di
    cmp byte [rbx+8], '<'
    jne .di
    add rbx, 9
    garg "gx"
    garg "gy"
    garg "gw"
    garg "gh"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "call doomblit",10
    jmp endline
.di:
    cmp dword [rbx+4], "idle"
    jne bad
    cmp byte [rbx+8], '>'
    jne bad
    add rbx, 9
    say "call doomidle",10
    jmp endline
.g3b:
    cmp dword [rbx], "flip"
    jne .g4
    cmp byte [rbx+4], '>'
    jne .g4
    add rbx, 5
    say "call flip",10
    jmp endline
.g4:
    cmp dword [rbx], "ink<"
    jne .i2
    add rbx, 4
    push qword 0
    jmp .ink
.i2:
    cmp dword [rbx], "ink2"
    jne .g4b
    cmp byte [rbx+4], '<'
    jne .g4b
    add rbx, 5
    push qword 1
.ink:
    garg "cr"
    garg "cg"
    garg "cb"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    pop rax
    test rax, rax
    jnz .two
    say "call ink",10
    jmp endline
.two:
    say "call ink2",10
    jmp endline
.g4b:
    cmp dword [rbx], "gfxo"
    jne .g4c
    cmp word [rbx+4], "ff"
    jne .g4c
    cmp byte [rbx+6], '>'
    jne .g4c
    add rbx, 7
    say "call gfxoff",10
    jmp endline
.g4c:
    cmp dword [rbx], "shap"
    jne .g5
    cmp word [rbx+4], "e<"
    jne .g5
    add rbx, 6
    garg "gx"
    garg "gy"
    garg "gw"
    garg "gh"
    garg "gr"
    garg "ga"
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "call shape",10
    jmp endline
.g5:
    cmp dword [rbx], "labe"
    jne .g9
    cmp word [rbx+4], "l<"
    jne .g9
    add rbx, 6
    garg "gx"
    garg "gy"
    call skipsp
    cmp byte [rbx], '!'
    jne .lv
    inc rbx
    say "call glabel",10
    call lit
    xor eax, eax
    call emit
    jmp .le
.lv:
    call ident
    test rcx, rcx
    jz bad
    mov r8, rsi
    mov r9, rcx
    call find
    cmp rax, -1
    je bad
    cmp byte [vtype+rax], 1
    jne bad
    say "mov si, v_"
    call name
    say 10,"call gtext",10
.le:
    call skipsp
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    jmp endline
.g9:
    cmp dword [rbx], "show"
    jne assign
    cmp byte [rbx+4], '<'
    je show

; name-term [op term]...   (left to right, inverted: - adds, + subtracts, \ multiplies, * divides)
assign:
    call ident
    test rcx, rcx
    jz bad
    cmp byte [rbx], '-'
    jne bad
    inc rbx
    push rsi            ; target name
    push rcx
    cmp dword [rbx], "gran"
    jne .plain
    cmp word [rbx+4], "t<"
    jne .plain
    add rbx, 6
    call callfn
    jmp store
.plain:
    cmp byte [rbx], '!'
    je text_assign
    cmp dword [rbx], "impu"
    jne .p2
    cmp word [rbx+4], "t<"
    je text_imput
.p2:
    cmp dword [rbx], "num<"
    jne .p3
    add rbx, 4
    call ident
    test rcx, rcx
    jz bad
    mov r8, rsi
    mov r9, rcx
    call find
    cmp rax, -1
    je bad
    cmp byte [vtype+rax], 1
    jne bad
    say "mov si, v_"
    call name
    say 10,"call atoi",10
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    jmp store
.p3:
    cmp dword [rbx], "run<"
    jne .p4
    add rbx, 4
    call ident
    test rcx, rcx
    jz bad
    mov r8, rsi
    mov r9, rcx
    call find
    cmp rax, -1
    je bad
    cmp byte [vtype+rax], 1
    jne bad
    say "mov si, v_"
    call name
    say 10,"call runapp",10
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    jmp store
.p4:
    cmp dword [rbx], "key>"
    jne .p5
    add rbx, 4
    say "call getkey",10
    jmp store
.p5:
    cmp dword [rbx], "rand"
    jne .p6
    cmp byte [rbx+4], '<'
    jne .p6
    add rbx, 5
    say "mov bx, "
    call term
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say 10,"call rand",10
    jmp store
.p6:
    cmp dword [rbx], "scan"
    jne .p6b
    cmp byte [rbx+4], '>'
    jne .p6b
    add rbx, 5
    say "call scankey",10
    jmp store
.p6b:
    cmp dword [rbx], "mous"
    jne .p7
    cmp byte [rbx+4], 'e'
    jne .p7
    cmp byte [rbx+6], '>'
    jne .p7
    mov al, [rbx+5]
    cmp al, 'x'
    je .mx
    cmp al, 'y'
    je .my
    cmp al, 'b'
    jne .p7
    add rbx, 7
    say "mov ax, [mb]",10
    jmp store
.mx:
    add rbx, 7
    say "mov ax, [mx]",10
    jmp store
.my:
    add rbx, 7
    say "mov ax, [my]",10
    jmp store
.p7:
    cmp dword [rbx], "peek"
    jne .math
    cmp byte [rbx+4], '<'
    jne .math
    add rbx, 5
    call address
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "xor ax, ax",10,"mov al, [es:bx]",10
    jmp store
.math:
    say "mov ax, "
    call term
    say 10
ops:
    movzx eax, byte [rbx]
    cmp al, '-'
    je operand
    cmp al, '+'
    je operand
    cmp al, '\'
    je operand
    cmp al, '*'
    jne store
operand:
    inc rbx
    push rax
    say "mov cx, "
    call term
    say 10
    pop rax
    cmp al, '-'
    je op_add
    cmp al, '+'
    je op_sub
    cmp al, '\'
    je op_mul
    say "xor dx, dx",10,"test cx, cx",10,"jz divzero",10,"div cx",10
    jmp ops
op_add:
    say "add ax, cx",10
    jmp ops
op_sub:
    say "sub ax, cx",10
    jmp ops
op_mul:
    say "mul cx",10
    jmp ops
store:
    pop r9
    pop r8
    call find
    cmp rax, -1
    jne chk
    cmp r14, 256
    jae bad
    mov [vptr+r14*8], r8
    mov [vlen+r14*8], r9
    mov rax, r14            ; find returned -1: use the new slot
    inc r14
chk:
    cmp byte [vtype+rax], 0
    jne bad
known:
    say "mov [v_"
    call name
    say "], ax",10
    jmp endline

; ?123? or a variable name -> prints the NASM operand
term:
    cmp byte [rbx], '?'
    jne .var
    inc rbx
    xor r10d, r10d
    mov r15, rbx
.d: movzx eax, byte [rbx]
    sub eax, '0'
    cmp eax, 9
    ja .end
    imul r10d, r10d, 10
    add r10d, eax
    cmp r10d, 65535
    ja bad
    inc rbx
    jmp .d
.end:
    cmp rbx, r15
    je bad
    cmp byte [rbx], '?'
    jne bad
    inc rbx
    mov eax, r10d
    jmp number
.var:
    call ident
    test rcx, rcx
    jz bad
    mov r8, rsi
    mov r9, rcx
    call find
    cmp rax, -1
    je bad
    cmp byte [vtype+rax], 0
    jne bad
    say "[v_"
    call name
    say "]"
    ret

; ---- blocks ----
do_if:
    add rbx, 3
    mov al, 0
    call newblock
    call cond
    say " if_f"
    call topid
    say 10
    jmp endline

do_else:
    call top            ; al = kind of the open block
    cmp al, 0
    jne bad
    mov rax, [depth]
    mov byte [bkind+rax-1], 1
    say "jmp if_e"
    call topid
    say 10,"if_f"
    call topid
    say ":",10
    add rbx, 4
    jmp endline

do_end:
    call top
    cmp al, 1
    ja bad
    je .had_else
    say "if_f"
    jmp .close
.had_else:
    say "if_e"
.close:
    call topid
    say ":",10
    dec qword [depth]
    add rbx, 3
    jmp endline

do_spin:                ; spin<?10?> ... stop
    add rbx, 5
    mov al, 2
    call newblock
    say "mov ax, "
    call term
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say 10,"mov [c_"
    call topid
    say "], ax",10,"s_"
    call topid
    say ":",10,"cmp word [c_"
    call topid
    say "], 0",10,"je x_"
    call topid
    say 10,"dec word [c_"
    call topid
    say "]",10
    jmp endline

do_keep:                ; keep<x}?5?> ... stop
    add rbx, 5
    mov al, 3
    call newblock
    say "s_"
    call topid
    say ":",10
    call cond
    say " x_"
    call topid
    say 10
    jmp endline

do_forever:
    add rbx, 8
    mov al, 4
    call newblock
    say "s_"
    call topid
    say ":",10
    jmp endline

do_stop:
    call top
    cmp al, 2
    jb bad
    cmp al, 4
    ja bad
    say "jmp s_"
    call topid
    say 10
    call top
    cmp al, 2
    jne .x
    say "c_"            ; spin counter, never executed
    call topid
    say ": dw 0",10
.x: say "x_"
    call topid
    say ":",10
    dec qword [depth]
    add rbx, 4
    jmp endline

do_forge:               ; forge<name> ... seal
    cmp qword [depth], 0
    jne bad
    add rbx, 6
    mov al, 5
    call newblock
    call ident
    test rcx, rcx
    jz bad
    mov r8, rsi
    mov r9, rcx
    call findfn
    cmp rax, -1
    jne bad                 ; defined twice
    mov rax, [nfn]
    cmp rax, 256
    jae bad
    mov [fptr+rax*8], r8
    mov [flen+rax*8], r9
    mov qword [pcount], 0
    say "jmp q_"
    call topid
    say 10,"fn_"
    call name
    say ":",10,"pop dx",10
    call params
    mov rax, [nfn]
    mov rcx, [pcount]
    mov [fargs+rax*8], rcx
    inc qword [nfn]
    say "push dx",10
    jmp endline

do_seal:
    call top
    cmp al, 5
    jne bad
    say "xor ax, ax",10,"ret",10,"q_"
    call topid
    say ":",10
    dec qword [depth]
    add rbx, 4
    jmp endline

do_take:                ; take<value>  (returns from the function)
    cmp qword [depth], 0
    je bad
    cmp byte [bkind], 5
    jne bad
    add rbx, 5
    say "mov ax, "
    call term
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say 10,"ret",10
    jmp endline

do_grant:
    add rbx, 6
    call callfn
    jmp endline

; forge<name a b>: pop each parameter, last one first
params:
    call skipsp
    cmp byte [rbx], '>'
    je .done
    call ident
    test rcx, rcx
    jz bad
    push rsi
    push rcx
    inc qword [pcount]
    call params
    pop r9
    pop r8
    call find
    cmp rax, -1
    jne .have
    cmp r14, 256
    jae bad
    mov [vptr+r14*8], r8
    mov [vlen+r14*8], r9
    mov rax, r14
    inc r14
.have:
    cmp byte [vtype+rax], 0
    jne bad
    say "pop word [v_"
    call name
    say "]",10
    ret
.done:
    inc rbx
    ret

; grant<name ?1? x>: push every argument, then call
callfn:
    call ident
    test rcx, rcx
    jz bad
    push rsi
    push rcx
    mov qword [pcount], 0
.arg:
    call skipsp
    cmp byte [rbx], '>'
    je .go
    say "mov ax, "
    call term
    say 10,"push ax",10
    inc qword [pcount]
    jmp .arg
.go:
    inc rbx
    pop r9
    pop r8
    mov rax, [ncall]
    cmp rax, 2048
    jae bad
    mov [cptr+rax*8], r8
    mov [clen+rax*8], r9
    mov rcx, [pcount]
    mov [cargs+rax*8], rcx
    mov [cline+rax*8], r13
    inc qword [ncall]
    say "call fn_"
    call name
    say 10
    ret

; name> -> r8/r9
fname:
    call ident
    test rcx, rcx
    jz bad
    mov r8, rsi
    mov r9, rcx
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    ret

; open a block of kind al
newblock:
    mov rcx, [depth]
    cmp rcx, 64
    jae bad
    mov [bkind+rcx], al
    mov rax, [nlabel]
    inc rax
    mov [nlabel], rax
    mov [bstack+rcx*8], rax
    inc qword [depth]
    ret

; al = kind of the innermost block
top:
    mov rax, [depth]
    test rax, rax
    jz bad
    movzx eax, byte [bkind+rax-1]
    ret

; cmp [anb|ro cmp]... >   ends with "je" so the caller adds the label
cond:
    call compare
    say "mov [cnd], al",10
.more:
    call skipsp
    cmp word [rbx], "ro"
    je .or
    cmp word [rbx], "an"
    jne .close
    cmp byte [rbx+2], 'b'
    jne .close
    add rbx, 3
    call skipsp
    call compare
    say "and [cnd], al",10
    jmp .more
.or:
    add rbx, 2
    call skipsp
    call compare
    say "or [cnd], al",10
    jmp .more
.close:
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "cmp byte [cnd], 0",10,"je"
    ret

; a OP b  ->  al = 1 if true
;   . equals  , not equals  } greater  { less  }. >=  {. <=
compare:
    mov r10, rbx
    call ident
    test rcx, rcx
    jz .num
    mov r8, rsi
    mov r9, rcx
    call find
    cmp rax, -1
    je .num
    cmp byte [vtype+rax], 1
    jne .num
    say "mov si, v_"
    call name
    say 10
    mov al, [rbx]
    cmp al, '.'
    je .tok
    cmp al, ','
    jne bad
.tok:
    inc rbx
    push rax
    cmp byte [rbx], '!'
    jne bad
    inc rbx
    say "call cmplit",10
    call lit
    xor eax, eax
    call emit
    pop rax
    cmp al, '.'
    je .eq
    say "setne al",10
    ret
.num:
    mov rbx, r10
    say "mov ax, "
    call term
    say 10
    mov al, [rbx]
    inc rbx
    mov ah, al
    cmp al, '.'
    je .got
    cmp al, ','
    je .got
    cmp al, '}'
    je .maybe
    cmp al, '{'
    jne bad
.maybe:
    cmp byte [rbx], '.'
    jne .got
    inc rbx
    or ah, 128
.got:
    movzx eax, ah
    push rax
    say "mov cx, "
    call term
    say 10,"cmp ax, cx",10
    pop rax
    cmp al, '.'
    je .eq
    cmp al, ','
    je .ne
    cmp al, '}'
    je .gt
    cmp al, '{'
    je .lt
    cmp al, '}' | 128
    je .ge
    say "setbe al",10
    ret
.eq:
    say "sete al",10
    ret
.ne:
    say "setne al",10
    ret
.gt:
    say "seta al",10
    ret
.lt:
    say "setb al",10
    ret
.ge:
    say "setae al",10
    ret

skipsp:
    cmp byte [rbx], ' '
    jne .r
    inc rbx
    jmp skipsp
.r: ret

do_burn:                ; burn<?10?> ... ash   (ember counts 10 down to 1)
    add rbx, 5
    mov al, 6
    call newblock
    say "mov ax, "
    call term
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    lea r8, [ember]
    mov r9, 5
    call find
    cmp rax, -1
    jne .known
    cmp r14, 256
    jae bad
    mov [vptr+r14*8], r8
    mov [vlen+r14*8], r9
    inc r14
.known:
    say 10,"mov [c_"
    call topid
    say "], ax",10,"s_"
    call topid
    say ":",10,"mov ax, [c_"
    call topid
    say "]",10,"test ax, ax",10,"jz x_"
    call topid
    say 10,"mov [v_ember], ax",10,"dec word [c_"
    call topid
    say "]",10
    jmp endline

do_ash:
    call top
    cmp al, 6
    jne bad
    say "jmp s_"
    call topid
    say 10,"c_"
    call topid
    say ": dw 0",10,"x_"
    call topid
    say ":",10
    dec qword [depth]
    mov r15, [depth]
.outer:
    test r15, r15
    jz .noouter
    dec r15
    cmp byte [bkind+r15], 6
    jne .outer
    say "mov ax, [c_"
    mov rax, [bstack+r15*8]
    call number
    say "]",10,"inc ax",10,"mov [v_ember], ax",10
.noouter:
    add rbx, 3
    jmp endline

do_poke:                ; poke<address value>
    add rbx, 5
    call address
    call skipsp
    say "mov ax, "
    call term
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say 10,"mov [es:bx], al",10
    jmp endline

; ?0..1048575? [-offset]  or a variable  ->  es:bx
address:
    cmp byte [rbx], '?'
    jne .var
    inc rbx
    xor r10d, r10d
    mov r15, rbx
.d: movzx eax, byte [rbx]
    sub eax, '0'
    cmp eax, 9
    ja .end
    imul r10d, r10d, 10
    add r10d, eax
    cmp r10d, 1048575
    ja bad
    inc rbx
    jmp .d
.end:
    cmp rbx, r15
    je bad
    cmp byte [rbx], '?'
    jne bad
    inc rbx
    say "mov ax, "
    mov eax, r10d
    shr eax, 4
    call number
    say 10,"mov es, ax",10,"mov bx, "
    mov eax, r10d
    and eax, 15
    call number
    say 10
    jmp .offset
.var:
    say "xor ax, ax",10,"mov es, ax",10,"mov bx, "
    call term
    say 10
.offset:
    cmp byte [rbx], '-'     ; minus adds, as always
    jne .r
    inc rbx
    say "add bx, "
    call term
    say 10
.r: ret

; show<!text!>  or  show<name>
show:                   ; show<!text! ~ name ~ ...>
    add rbx, 5
.part:
    cmp byte [rbx], '!'
    jne .var
    inc rbx
    say "call print",10
    call lit
    xor eax, eax
    call emit
    jmp .next
.var:
    call ident
    test rcx, rcx
    jz bad
    mov r8, rsi
    mov r9, rcx
    call find
    cmp rax, -1
    je bad
    movzx eax, byte [vtype+rax]
    test eax, eax
    jnz .txt
    say "mov ax, [v_"
    call name
    say "]",10,"call printnum",10
    jmp .next
.txt:
    say "mov si, v_"
    call name
    say 10,"call prints",10
.next:
    call skipsp
    mov al, [rbx]
    cmp al, '~'
    jne .close
    inc rbx
    call skipsp
    jmp .part
.close:
    cmp al, '>'
    jne bad
    inc rbx
    say "call nl",10
    jmp endline

; text literal: rbx is after the opening !, emits db lines, eats the closing !
lit:
    mov qword [lcount], 0
.c: mov al, [rbx]
    test al, al
    jz bad
    cmp al, 10
    je bad
    cmp al, '\'
    jne .q
    cmp byte [rbx+1], '!'
    jne .put
    inc rbx
    mov al, '!'
    jmp .put
.q: cmp al, '!'
    je .end
.put:
    call emit
    inc qword [lcount]
    inc rbx
    jmp .c
.end:
    inc rbx
    ret

; name r8/r9 as a text variable
decltext:
    call find
    cmp rax, -1
    jne .k
    cmp r14, 256
    jae bad
    mov [vptr+r14*8], r8
    mov [vlen+r14*8], r9
    mov byte [vtype+r14], 1
    inc r14
    ret
.k: cmp byte [vtype+rax], 1
    jne bad
    ret

text_assign:            ; name-!text!   (up to 63 characters)
    pop r9
    pop r8
    call decltext
    inc rbx
    say "mov di, v_"
    call name
    say 10,"call setstr",10
    call lit
    cmp qword [lcount], 63
    ja bad
    xor eax, eax
    call emit
    jmp endline

text_imput:             ; name-imput<!prompt!>
    pop r9
    pop r8
    call decltext
    add rbx, 6
    cmp byte [rbx], '!'
    jne bad
    inc rbx
    say "call print",10
    call lit
    xor eax, eax
    call emit
    cmp byte [rbx], '>'
    jne bad
    inc rbx
    say "mov di, v_"
    call name
    say 10,"call readline",10
    jmp endline

; only spaces or a comment may follow a statement
endline:
    mov al, [rbx]
    test al, al
    jz done
    cmp al, 10
    je skip
    cmp al, '/'
    je skip
    cmp al, ' '
    je trail
    cmp al, 9
    je trail
    cmp al, 13
    jne bad
trail:
    inc rbx
    jmp endline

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

; ---- runtime code and variables ----
done:
    cmp qword [depth], 0
    jne noend
    xor r15, r15
.calls:
    cmp r15, [ncall]
    jae .checked
    mov r8, [cptr+r15*8]
    mov r9, [clen+r15*8]
    mov r13, [cline+r15*8]
    call findfn
    cmp rax, -1
    je bad                  ; no such function
    mov rcx, [cargs+r15*8]
    cmp rcx, [fargs+rax*8]
    jne bad                 ; wrong number of inputs
    inc r15
    jmp .calls
.checked:
    cmp byte [appmode], 0
    je .halt
    say "h: mov sp, [appsp]",10,"retf",10,"appsp: dw 0",10
    jmp .rt
.halt:
    say "h: hlt",10,"jmp h",10,10
    say "loaddir: mov si, ddap",10,"mov ah, 0x42",10,"mov dl, [0x5f0]",10,"int 0x13",10,"ret",10
    say "ddap: db 16, 0",10,"dw 1, 0x600, 0",10,"dq 65",10
    say "adap: db 16, 0",10,"dw 120, 0, 0x2000",10,"dq 66",10
    say "runapp: push si",10,"call loaddir",10,"pop si",10,"jc .no",10,"mov bx, 0x600",10,"xor cx, cx",10
    say ".e: cmp byte [bx], 0",10,"je .no",10,"push si",10,"mov di, bx",10
    say ".c: mov al, [si]",10,"cmp al, [di]",10,"jne .n",10,"test al, al",10,"jz .f",10,"inc si",10,"inc di",10,"jmp .c",10
    say ".n: pop si",10,"add bx, 16",10,"inc cx",10,"cmp cx, 32",10,"jb .e",10,".no: xor ax, ax",10,"ret",10
    say ".f: pop si",10,"shl cx, 7",10,"add cx, 66",10,"mov [adap+8], cx",10,"mov si, adap",10,"mov ah, 0x42",10,"mov dl, [0x5f0]",10,"int 0x13",10,"jc .no",10
    say "mov ax, 0x2000",10,"mov es, ax",10,"cmp word [es:0], 'KV'",10,"jne .no",10,"cmp word [es:2], 'EX'",10,"jne .no",10,"xor ax, ax",10,"mov es, ax",10,"call 0x2000:0x0004",10
    say "xor ax, ax",10,"mov ds, ax",10,"mov es, ax",10,"cld",10,"mov ax, 1",10,"ret",10
    say "listapps: call loaddir",10,"jc .d",10,"mov bx, 0x600",10
    say ".l: cmp byte [bx], 0",10,"je .d",10,"mov si, bx",10,"push bx",10,"call prints",10,"mov ax, 0x0e20",10,"xor bh, bh",10,"int 0x10",10,"pop bx",10,"add bx, 16",10,"cmp bx, 0x800",10,"jb .l",10,".d: jmp nl",10
.rt:
    say "getkey: mov ah, 1",10,"int 0x16",10,"jz .n",10,"xor ah, ah",10,"int 0x16",10,"xor ah, ah",10,"ret",10,".n: xor ax, ax",10,"ret",10
    say "nap: mov bx, ax",10,"test bx, bx",10,"jz .d",10,".s: mov cx, [ss:0x46c]",10,".w: sti",10,"hlt",10,"cmp cx, [ss:0x46c]",10,"je .w",10,"dec bx",10,"jnz .s",10,".d: ret",10
    say "rand: test bx, bx",10,"jnz .ok",10,"xor ax, ax",10,"ret",10,".ok: imul ax, [seed], 25173",10,"add ax, 13849",10,"mov [seed], ax",10,"xor ax, [ss:0x46c]",10,"ror ax, 7",10,"xor dx, dx",10,"div bx",10,"mov ax, dx",10,"ret",10,"seed: dw 1",10
    say "cnd: db 0",10
    say "divzero: call print",10,"db 'divide by 0', 0",10,"jmp h",10
    say "print: pop si",10,".c: lodsb",10,"test al, al",10,"jz .e",10,"mov ah, 0x0e",10,"xor bh, bh",10,"int 0x10",10,"jmp .c",10,".e: jmp si",10
    say "printnum: mov bx, 10",10,"xor cx, cx",10,".d: xor dx, dx",10,"div bx",10,"push dx",10,"inc cx",10,"test ax, ax",10,"jnz .d",10
    say ".o: pop ax",10,"add al, '0'",10,"mov ah, 0x0e",10,"xor bh, bh",10,"int 0x10",10,"loop .o",10
    say "ret",10,"nl: mov ax, 0x0e0d",10,"int 0x10",10,"mov al, 10",10,"int 0x10",10,"ret",10
    say "prints: lodsb",10,"test al, al",10,"jz .e",10,"mov ah, 0x0e",10,"xor bh, bh",10,"int 0x10",10,"jmp prints",10,".e: ret",10
    say "cmplit: pop di",10,"xor dx, dx",10,".l: lodsb",10,"mov ah, [di]",10,"inc di",10,"cmp al, ah",10,"je .s",10,"mov dl, 1",10
    say ".s: test ah, ah",10,"jnz .l",10,"push di",10,"test dl, dl",10,"ret",10
    say "atoi: xor ax, ax",10,"mov bx, 10",10,".l: movzx cx, byte [si]",10,"sub cl, '0'",10,"cmp cl, 9",10,"ja .d",10
    say "mul bx",10,"add ax, cx",10,"inc si",10,"jmp .l",10,".d: ret",10
    say "setstr: mov ax, ds",10,"mov es, ax",10,"pop si",10,".l: lodsb",10,"stosb",10,"test al, al",10,"jnz .l",10,"jmp si",10
    say "readline: mov ax, ds",10,"mov es, ax",10,"mov cx, di",10
    say ".k: xor ah, ah",10,"int 0x16",10,"cmp al, 13",10,"je .d",10,"cmp al, 8",10,"je .b",10,"cmp al, 32",10,"jb .k",10
    say "mov bx, di",10,"sub bx, cx",10,"cmp bx, 62",10,"jae .k",10,"stosb",10,"mov ah, 0x0e",10,"xor bh, bh",10,"int 0x10",10,"jmp .k",10
    say ".b: cmp di, cx",10,"je .k",10,"dec di",10,"mov ax, 0x0e08",10,"xor bh, bh",10,"int 0x10",10,"mov ax, 0x0e20",10,"int 0x10",10,"mov ax, 0x0e08",10,"int 0x10",10,"jmp .k",10
    say ".d: xor al, al",10,"stosb",10,"jmp nl",10
    xor r15, r15
vars:
    cmp r15, r14
    jae finish
    say "v_"
    mov rsi, [vptr+r15*8]
    mov rdx, [vlen+r15*8]
    call write
    cmp byte [vtype+r15], 0
    jne .t
    say ": dw 0",10
    jmp .n
.t: say ": times 64 db 0",10
.n: inc r15
    jmp vars
finish:
    say "%include 'compiler/gfx.inc'",10
    cmp byte [appmode], 0
    je .os
    say "times 61440-($-$$) db 0",10
    jmp .exit
.os:
    say "times 512+64*512-($-$$) db 0",10
.exit:
    mov eax, 60
    xor edi, edi
    syscall

; ---- helpers ----
; ZF set if al can follow a bare keyword
isend:
    cmp al, 0
    je .r
    cmp al, ' '
    je .r
    cmp al, 9
    je .r
    cmp al, 10
    je .r
    cmp al, 13
    je .r
    cmp al, '/'
.r: ret

topid:
    mov rax, [depth]
    mov rax, [bstack+rax*8-8]
    jmp number

toobig:
    mov eax, 1
    mov edi, 2
    lea rsi, [bigmsg]
    mov edx, biglen
    syscall
    mov eax, 60
    mov edi, 1
    syscall

noend:
    mov eax, 1
    mov edi, 2
    lea rsi, [endmsg]
    mov edx, endlen
    syscall
    mov eax, 60
    mov edi, 1
    syscall

; read a name at rbx -> rsi = start, rcx = length
ident:
    mov rsi, rbx
.l: mov al, [rbx]
    cmp al, '_'
    je .ok
    mov dl, al
    or dl, 32
    sub dl, 'a'
    cmp dl, 25
    jbe .ok
    cmp rbx, rsi
    je .end
    sub al, '0'
    cmp al, 9
    ja .end
.ok:
    inc rbx
    jmp .l
.end:
    mov rcx, rbx
    sub rcx, rsi
    ret

; look up name r8/r9 -> rax = index or -1
find:
    xor eax, eax
.l: cmp rax, r14
    jae .no
    cmp [vlen+rax*8], r9
    jne .next
    mov rsi, r8
    mov rdi, [vptr+rax*8]
    mov rcx, r9
    repe cmpsb
    je .yes
.next:
    inc rax
    jmp .l
.no:
    mov rax, -1
.yes:
    ret

; look up function r8/r9 -> rax = index or -1
findfn:
    xor eax, eax
.l: cmp rax, [nfn]
    jae .no
    cmp [flen+rax*8], r9
    jne .next
    mov rsi, r8
    mov rdi, [fptr+rax*8]
    mov rcx, r9
    repe cmpsb
    je .yes
.next:
    inc rax
    jmp .l
.no:
    mov rax, -1
.yes:
    ret

name:
    mov rsi, r8
    mov rdx, r9
    jmp write

; al = byte, prints "db N"
emit:
    movzx r10d, al
    say "db "
    mov eax, r10d
    call number
    say 10
    ret

; print eax in decimal
number:
    lea rdi, [num+16]
    mov ecx, 10
.d: xor edx, edx
    div ecx
    add dl, '0'
    dec rdi
    mov [rdi], dl
    test eax, eax
    jnz .d
    mov rsi, rdi
    lea rdx, [num+16]
    sub rdx, rdi
write:
    mov eax, 1
    mov edi, 1
    syscall
    ret

; print the offending line to stderr and exit 1
bad:
    mov eax, 1
    mov edi, 2
    lea rsi, [errmsg]
    mov edx, errlen
    syscall
    xor edx, edx
.n: mov al, [r13+rdx]
    test al, al
    jz .p
    inc rdx
    cmp al, 10
    jne .n
.p: mov eax, 1
    mov edi, 2
    mov rsi, r13
    syscall
    mov eax, 60
    mov edi, 1
    syscall

section .data
ember  db "ember"
errmsg db "kova: bad line: "
errlen equ $-errmsg
endmsg db "kova: block not closed (end, stop or seal missing)",10
endlen equ $-endmsg
bigmsg db "kova: source file is over 64 KB",10
biglen equ $-bigmsg
