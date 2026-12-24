# Kova

My own programming language, with a compiler written from scratch in x86-64 assembly.
The goal is KOVA OS: an operating system written in Kova.

Status: text, numbers, math, conditions, loops, functions, raw memory and keyboard input work, and compile to a bootable image.

## Layout
- `compiler/` the Kova compiler (assembly)
- `os/` KOVA OS (Kova)
- `examples/` sample programs
- `docs/spec.kva` language spec

## Run
Needs nasm, ld, make and qemu.

    make run
    make run SRC=examples/hello.kva
