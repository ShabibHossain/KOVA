# Kova

A programming language with its compiler written in x86-64 assembly, and KOVA OS, a small 16-bit operating system written in Kova.

**Try it in your browser:** https://shabibhossain.github.io/KOVA/
Click the screen (it goes fullscreen and takes your mouse). It boots straight into the desktop.

## What works

**KOVA OS**
- Boots straight into the desktop
- Terminal: `help`, `ls`, `cat FILE`, `run FILE`, `clear`, `off`
- Run code inside the OS: press Run (or Ctrl+R) in the Code Editor
- Desktop (1360x680, 32-bit colour): windows you can drag, resize, minimize, maximize and close; taskbar showing open apps, menu, wallpaper colours, rubber-band and shift selection
- Apps: Files, Notepad, Code Editor (syntax colours), Snake, Calculator, Hello, Terminal
- Editors: line numbers, vertical scrolling, Shift+arrows, Ctrl+A/C/X/V/S
- Files: create, rename, delete (click twice to confirm), saved on disk

The desktop apps all live in `apps/desktop.kva`, built into one `.kvex` file that gets its own 64 KB segment.

**Kova language**

    / a comment
    age-?24?                 / number (0 to 65535)
    name-imput<!name? !>     / text from the keyboard (up to 62 typed)
    show<!hi ! ~ name>

Math is inverted and runs left to right: `-` adds, `+` subtracts, `\` multiplies, `*` divides.

    x-?10?-?5?               / 15

| Feature | Syntax |
| --- | --- |
| Conditions | `if<x}?5?>` ... `else` ... `end` |
| Compare | `.` equal, `,` not equal, `}` greater, `{` less, `}.` at least, `{.` at most |
| Combine | `anb` (and), `ro` (or) |
| Loops | `spin<?3?>` / `keep<x{?9?>` / `forever>` ... `stop` |
| Countdown | `burn<?3?>` ... `ash`, the current number is `ember` |
| Functions | `forge<add a b>` ... `seal`, `take<t>` returns, `r-grant<add ?2? ?3?>` calls |
| Text to number | `n-num<name>` |
| Memory | `v-peek<?1500?>`, `poke<?1500? ?65?>` |
| Other | `wipe>`, `nap<?5?>`, `r-rand<?10?>` |

There are also built-ins for graphics (`gfx>`, `ink<>`, `shape<>`, `label<>`, `flip>`), the mouse and file slots. See `apps/desktop.kva` for how they are used.

## Limits
- Code run inside KOVA is interpreted and supports only part of Kova: `show`, numbers, math, `if`/`else`, `spin`/`keep`/`forever` loops and comments. Functions, text variables, input, `burn`, `anb`/`ro` and graphics need the compiler on your PC.
- No decimals, booleans, negative numbers or arrays. Math wraps around above 65535.
- Variables are global, and loop counters are shared, so recursion is unreliable.
- 8 files of 2 KB each. No horizontal scrolling or mouse text selection.
- The web demo forgets changes when reloaded.
- No multitasking, memory protection or networking. 32-bit mode is planned.

## Run it
Needs nasm, ld, make, python3 and qemu.

    make run                            # KOVA OS
    make run SRC=examples/hello.kva     # run one program
    make test                           # compiler tests
    make web                            # rebuild the browser demo

## Layout
- `compiler/` the compiler and graphics runtime (assembly)
- `os/` boots the desktop (Kova)
- `apps/` the desktop (Kova)
- `examples/` sample programs
- `tests/` compiler tests
- `tools/` disk image builder
- `files/` starter files for a new disk
- `docs/` web demo and `spec.kva` (the original design, which describes more than is built)
