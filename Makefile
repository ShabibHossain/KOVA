SRC ?= os/kernel.kva

all: build/os.bin

build:
	mkdir -p build

build/kovac: compiler/kovac.asm | build
	nasm -f elf64 $< -o build/kovac.o
	ld build/kovac.o -o $@

build/os.bin: build/kovac $(SRC) FORCE
	./build/kovac < $(SRC) > build/os.asm
	nasm -f bin build/os.asm -o $@

run: build/os.bin
	qemu-system-x86_64 -drive format=raw,file=$<

clean:
	rm -rf build

FORCE:
.PHONY: all run clean FORCE

# rebuild the browser demo image (v86 needs at least 1 MB)
web: build/os.bin
	cp build/os.bin docs/os.bin
	truncate -s 1M docs/os.bin
.PHONY: web
