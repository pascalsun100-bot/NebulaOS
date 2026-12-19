CFLAGS = -m32 -march=i386 -Os -std=gnu11 -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -mno-sse -mno-mmx -msoft-float -mpreferred-stack-boundary=2 -Iinclude -Wall -Wextra -Werror

OBJS = build/entry.o build/kmain.o build/idt.o build/rtc.o \
       build/vga.o build/keyboard.o build/sched.o build/heap.o \
       build/ramfs.o build/shell.o build/snake.o build/guess.o build/editor.o

all: NebulaOS.iso

build:
	mkdir -p build

build/boot.bin: boot/boot.S | build
	as --32 boot/boot.S -o build/boot.o
	ld -m elf_i386 -Ttext 0x7c00 --oformat binary build/boot.o -o build/boot.bin

build/entry.o: boot/entry.S | build
	gcc -m32 -c boot/entry.S -o build/entry.o

build/kmain.o: kernel/kmain.c include/*.h | build
	gcc $(CFLAGS) -c kernel/kmain.c -o build/kmain.o

build/idt.o: kernel/idt.c include/*.h | build
	gcc $(CFLAGS) -c kernel/idt.c -o build/idt.o

build/rtc.o: kernel/rtc.c include/*.h | build
	gcc $(CFLAGS) -c kernel/rtc.c -o build/rtc.o

build/vga.o: drivers/vga.c include/*.h | build
	gcc $(CFLAGS) -c drivers/vga.c -o build/vga.o

build/keyboard.o: drivers/keyboard.c include/*.h | build
	gcc $(CFLAGS) -c drivers/keyboard.c -o build/keyboard.o

build/sched.o: scheduler/sched.c include/*.h | build
	gcc $(CFLAGS) -c scheduler/sched.c -o build/sched.o

build/heap.o: memory/heap.c include/*.h | build
	gcc $(CFLAGS) -c memory/heap.c -o build/heap.o

build/ramfs.o: filesystem/ramfs.c include/*.h | build
	gcc $(CFLAGS) -c filesystem/ramfs.c -o build/ramfs.o

build/shell.o: shell/shell.c include/*.h | build
	gcc $(CFLAGS) -c shell/shell.c -o build/shell.o

build/snake.o: apps/snake.c include/*.h | build
	gcc $(CFLAGS) -c apps/snake.c -o build/snake.o

build/guess.o: apps/guess.c include/*.h | build
	gcc $(CFLAGS) -c apps/guess.c -o build/guess.o

build/editor.o: apps/editor.c include/*.h | build
	gcc $(CFLAGS) -c apps/editor.c -o build/editor.o

build/kernel.bin: $(OBJS) boot/link.ld
	ld -m elf_i386 -T boot/link.ld $(OBJS) -o build/kernel.elf
	objcopy -O binary build/kernel.elf build/kernel.bin

NebulaOS.iso: build/boot.bin build/kernel.bin scripts/image.py
	python3 scripts/image.py

run: NebulaOS.iso
	qemu-system-i386 -m 64 -boot d -cdrom NebulaOS.iso -nic none -rtc base=localtime

clean:
	rm -rf build NebulaOS.iso

.PHONY: all run clean
