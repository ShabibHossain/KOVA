#!/bin/sh
# builds build/doom.blob: header sector, 32-bit Doom, then the WAD
set -e
cd "$(dirname "$0")/../.."
S=doom/doomgeneric/doomgeneric
O=build/doomobj
mkdir -p $O
CF="-m32 -march=i686 -O2 -std=gnu99 -ffreestanding -fno-builtin -fno-pic -fno-stack-protector -mno-sse -mno-mmx -fcf-protection=none -fno-asynchronous-unwind-tables -U_FORTIFY_SOURCE -D__NO_CTYPE -DDOOMGENERIC_RESX=320 -DDOOMGENERIC_RESY=200 -I$S -w"
names=$(sed -n 's/^SRC_DOOM = //p' $S/Makefile | sed 's/doomgeneric_xlib.o//')
objs="$O/start.o $O/platform.o $O/libc.o"
gcc -m32 -c doom/port/start.S -o $O/start.o
for f in platform libc; do gcc $CF -c doom/port/$f.c -o $O/$f.o; done
for o in $names; do gcc $CF -c $S/${o%.o}.c -o $O/$o; objs="$objs $O/$o"; done
ld -m elf_i386 -T doom/port/link.ld $objs $(gcc -m32 -print-libgcc-file-name) -o $O/doom.elf
objcopy -O binary $O/doom.elf $O/doom.bin
python3 - <<'P'
import struct
pad = lambda d: d + bytes(-len(d) % 512)
code = pad(open("build/doomobj/doom.bin", "rb").read())
wad = open("doom/doom1.wad", "rb").read()
head = pad(b"KDOM" + struct.pack("<III", len(code) // 512, len(pad(wad)) // 512, len(wad)))
open("build/doom.blob", "wb").write(head + code + pad(wad))
P
