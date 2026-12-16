# BareMetal32

[![Build and Boot Test](https://github.com/JAYESH-KANDPAL/baremetal32/actions/workflows/build.yml/badge.svg)](https://github.com/JAYESH-KANDPAL/baremetal32/actions/workflows/build.yml)

BareMetal32 is a freestanding 32-bit x86 (i386) educational kernel written in C11 and GNU assembly. It boots via GRUB using the Multiboot v1 protocol, initializes protected-mode segmentation and interrupt handling, parses the firmware physical memory map into a 4 KiB page-frame allocator, and provides an interactive kernel shell over both VGA text mode and COM1 serial.

## Highlights

- **Multiboot v1 & Freestanding Boot**: Assembly entry point (`src/boot.s`) preserves Multiboot magic/info pointers, zeros `.bss`, sets up a 16-byte-aligned 16 KiB stack, and enters `kmain`.
- **Protected-Mode Segmentation (GDT)**: Flat 4 GiB ring 0/3 code and data segments with segment register reload via far jump (`src/gdt.c`, `src/gdt_flush.s`).
- **Interrupts & Exceptions (IDT + 8259 PIC)**: 256-entry IDT (`src/idt.c`, `src/isr.s`), CPU exception handlers (0–31) with full register dumps, and remapped PIC IRQs (32–47).
- **Hardware Drivers**:
  - **VGA Text Console** (`0xB8000`) with hardware cursor updates, scrolling, and color support (`src/console.c`)
  - **COM1 Serial UART** (`0x3F8`, 115200 8N1) mirroring all kernel logs for headless automation (`src/serial.c`)
  - **PIT Timer** (`IRQ0`, 100 Hz monotonic tick counter in `src/timer.c`)
  - **PS/2 Keyboard** (`IRQ1`, US QWERTY scancode decoder + ring buffer in `src/keyboard.c`)
- **Physical Memory Manager (PMM)**: Parses the Multiboot memory map, protects low memory (`< 1 MiB`) and `__kernel_start..__kernel_end`, and manages 4 KiB physical frames with a bitmap allocator (`src/pmm.c`).
- **Interactive Kernel Shell**: Built-in `help`, `mem`, `ticks`, `echo`, `clear`, and `halt` commands usable over PS/2 or serial (`src/shell.c`).
- **Automated Verification**:
  - Host-side unit tests compiled with `-Wall -Wextra -Werror -fsanitize=address,undefined` (`make test`)
  - ELF32 & Multiboot v1 header validation (`make check`)
  - Headless QEMU boot and serial self-test verification in CI (`make boot-test`)

## Boot Flow

```mermaid
flowchart LR
    GRUB["GRUB (Multiboot v1)"] --> Boot["start (src/boot.s)\nClear BSS & 16B Stack"]
    Boot --> Serial["serial_init + console_init"]
    Serial --> GDT["gdt_init (Flat 4 GiB)"]
    GDT --> IDT["idt_init + PIC Remap"]
    IDT --> Dev["PIT (100 Hz) + PS/2 Kbd"]
    Dev --> PMM["pmm_init (Multiboot mmap)"]
    PMM --> Test["Kernel Self-Tests\n[BOOT_OK]"]
    Test --> Shell["shell_run (VGA + COM1)"]
```

## Requirements (Debian/Ubuntu)

```sh
sudo apt-get update
sudo apt-get install -y build-essential gcc-multilib binutils grub-pc-bin xorriso mtools qemu-system-x86
```

## Build, Test, and Run

```sh
make test       # Run host-side unit tests (ASan + UBSan)
make            # Build freestanding build/kernel.elf (-m32 -Wall -Wextra -Werror)
make check      # Validate Multiboot v1 header and ELF32 metadata
make iso        # Build bootable GRUB ISO (build/baremetal32.iso)
make boot-test  # Boot ISO headlessly in QEMU and assert [BOOT_OK] over COM1
make run        # Launch interactive QEMU window with serial stdio
```

## Project Layout

```text
.
├── .github/workflows/build.yml
├── docs/ARCHITECTURE.md
├── grub/grub.cfg
├── include/
│   ├── console.h
│   ├── fmt.h
│   ├── gdt.h
│   ├── idt.h
│   ├── io.h
│   ├── keyboard.h
│   ├── multiboot.h
│   ├── pmm.h
│   ├── serial.h
│   ├── shell.h
│   ├── string.h
│   └── timer.h
├── scripts/boot_test.sh
├── src/
│   ├── boot.s
│   ├── console.c
│   ├── fmt.c
│   ├── gdt.c
│   ├── gdt_flush.s
│   ├── idt.c
│   ├── isr.s
│   ├── kernel.c
│   ├── keyboard.c
│   ├── pmm.c
│   ├── serial.c
│   ├── shell.c
│   ├── string.c
│   └── timer.c
├── tests/
│   ├── test_fmt.c
│   └── test_pmm.c
├── linker.ld
└── Makefile
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for design decisions, memory layout, and hardware assumptions.

## Roadmap

- [x] COM1 serial logging and headless QEMU boot verification
- [x] Host-side unit tests for formatting and PMM with ASan/UBSan
- [x] GitHub Actions CI for unit tests, ELF/Multiboot validation, ISO build, and QEMU boot
- [x] GDT and IDT with 8259 PIC remapping and CPU exception dumps
- [x] Multiboot memory map parser and 4 KiB physical page-frame allocator
- [x] PIT timer, PS/2 keyboard driver, and interactive kernel shell
- [ ] x86 32-bit paging and virtual memory manager (VMM)
- [ ] Kernel heap (`kmalloc` / `kfree`)
- [ ] Ring-3 user mode and ELF loader
