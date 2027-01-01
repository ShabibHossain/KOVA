SRC ?= os/kernel.kva
APPS := $(patsubst apps/%.kva,build/%.kvex,$(wildcard apps/*.kva)) $(patsubst apps/%.asm,build/%.kvex,$(wildcard apps/*.asm))

# Doom goes on the disk only if the shareware WAD is there
DOOM := $(if $(wildcard doom/doom1.wad),build/doom.blob)

all: build/os.img

build:
	mkdir -p build

build/kovac: compiler/kovac.asm | build
	nasm -f elf64 $< -o build/kovac.o
	ld build/kovac.o -o $@

build/os.bin: build/kovac $(SRC) FORCE
	./build/kovac < $(SRC) > build/os.asm
	nasm -f bin build/os.asm -o $@

build/%.kvex: apps/%.kva build/kovac compiler/gfx.inc compiler/run.inc
	./build/kovac --app < $< > build/$*.asm
	nasm -f bin build/$*.asm -o $@

build/%.kvex: apps/%.asm | build
	nasm -f bin $< -o $@

build/doom.blob: doom/port/build.sh doom/port/start.S doom/port/link.ld doom/port/platform.c doom/port/libc.c doom/doom1.wad | build
	./doom/port/build.sh

build/os.img: build/os.bin $(APPS) $(DOOM) tools/mkdisk.py
	python3 tools/mkdisk.py $@ build/os.bin $(APPS) $(DOOM)

run: build/os.img
	python3 tools/run.py $<

# update the browser demo image
web: build/os.img
	rm -f build/web.img && python3 tools/mkdisk.py build/web.img build/os.bin $(APPS)
	head -c 541184 build/web.img > docs/os.bin   # never publish saved files
	truncate -s 1M docs/os.bin

clean:
	rm -rf build

FORCE:
.PHONY: all run web clean FORCE

test: build/kovac
	python3 tests/run.py
