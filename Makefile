SRC ?= os/kernel.kva
APPS := $(patsubst apps/%.kva,build/%.kvex,$(wildcard apps/*.kva)) $(patsubst apps/%.asm,build/%.kvex,$(wildcard apps/*.asm))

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

build/os.img: build/os.bin $(APPS) tools/mkdisk.py
	python3 tools/mkdisk.py $@ build/os.bin $(APPS)

run: build/os.img
	qemu-system-x86_64 -accel kvm -accel tcg -display gtk,show-menubar=off -drive format=raw,file=$<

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
