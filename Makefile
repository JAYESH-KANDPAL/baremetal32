CC      := gcc
HOST_CC := gcc
LD      := ld

CFLAGS  := -m32 -std=gnu11 -O2 -Wall -Wextra -Werror \
           -ffreestanding -fno-pie -fno-stack-protector \
           -fno-builtin -fno-asynchronous-unwind-tables \
           -fno-unwind-tables -Iinclude
ASFLAGS := -m32 -ffreestanding -fno-pie
LDFLAGS := -m elf_i386 -T linker.ld -nostdlib -z max-page-size=0x1000

HOST_CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Werror \
               -fno-builtin -fsanitize=address,undefined -Iinclude

BUILD   := build
C_SRCS  := $(wildcard src/*.c)
S_SRCS  := $(wildcard src/*.s)
OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(C_SRCS)) \
           $(patsubst src/%.s,$(BUILD)/%.o,$(S_SRCS))
HEADERS := $(wildcard include/*.h)

.PHONY: all test check iso boot-test run clean

all: $(BUILD)/kernel.elf

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.s | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/%.o: src/%.c $(HEADERS) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJECTS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS)

test: | $(BUILD)
	$(HOST_CC) $(HOST_CFLAGS) tests/test_fmt.c src/fmt.c -o $(BUILD)/test_fmt
	$(HOST_CC) $(HOST_CFLAGS) tests/test_pmm.c src/pmm.c src/string.c -o $(BUILD)/test_pmm
	$(HOST_CC) $(HOST_CFLAGS) tests/test_heap.c src/heap.c src/string.c -o $(BUILD)/test_heap
	./$(BUILD)/test_fmt
	./$(BUILD)/test_pmm
	./$(BUILD)/test_heap

check: $(BUILD)/kernel.elf
	grub-file --is-x86-multiboot $(BUILD)/kernel.elf
	readelf -h $(BUILD)/kernel.elf
	@echo "ELF and Multiboot checks passed."

iso: check
	mkdir -p $(BUILD)/isodir/boot/grub
	cp $(BUILD)/kernel.elf $(BUILD)/isodir/boot/kernel.elf
	cp grub/grub.cfg $(BUILD)/isodir/boot/grub/grub.cfg
	grub-mkrescue -o $(BUILD)/baremetal32.iso $(BUILD)/isodir

boot-test: iso
	sh scripts/boot_test.sh $(BUILD)/baremetal32.iso

run: iso
	qemu-system-i386 -cdrom $(BUILD)/baremetal32.iso -m 128M -serial stdio

clean:
	rm -rf $(BUILD)
