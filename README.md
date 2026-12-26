# BareMetal32

[![Build and Boot Test](https://github.com/JAYESH-KANDPAL/baremetal32/actions/workflows/build.yml/badge.svg)](https://github.com/JAYESH-KANDPAL/baremetal32/actions/workflows/build.yml)
[![Live Browser Demo](https://img.shields.io/badge/Live%20Demo-Boot%20in%20Browser-0ea5e9)](https://jayesh-kandpal.github.io/baremetal32/)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

BareMetal32 is a freestanding 32-bit x86 (i386) kernel written in strict C11 (`-Wall -Wextra -Werror`) and GNU assembly. It boots via GRUB Multiboot v1, configures protected-mode segmentation, interrupts, paging, a physical page-frame allocator, and a coalescing kernel heap, then drops into an interactive shell over both VGA text mode and COM1 serial.

**Try it live in your browser (WebAssembly x86 emulator, no install required):**
**[https://jayesh-kandpal.github.io/baremetal32/](https://jayesh-kandpal.github.io/baremetal32/)**

## Engineering Highlights

- **Multiboot v1 Bootstrap (`src/boot.s`, `linker.ld`)**: Preserves Multiboot magic/info pointers, zeros `.bss`, establishes a 16-byte-aligned 16 KiB stack, and exports kernel bounds (`__kernel_start`, `__kernel_end`) for memory protection.
- **Protected-Mode Segmentation (`src/gdt.c`, `src/gdt_flush.s`)**: Flat 4 GiB ring 0/3 code and data descriptors with segment reload via far jump.
- **Interrupts & 8259 PIC (`src/idt.c`, `src/isr.s`)**: 256-entry IDT, CPU exception handlers (0–31) with full register dumps, remapped dual PIC IRQs (32–47), and spurious IRQ7/IRQ15 ISR filtering.
- **Hardware Introspection & Drivers**:
  - **CPUID** vendor, family/model/stepping, and feature detection (`src/cpu.c`)
  - **VGA Text Console** (`0xB8000`) with hardware cursor control, scrolling, and color attributes (`src/console.c`)
  - **COM1 Serial UART** (`0x3F8`, 115200 8N1) mirroring all kernel output for headless CI (`src/serial.c`)
  - **8254 PIT Timer** (`IRQ0`, 100 Hz monotonic tick counter in `src/timer.c`)
  - **PS/2 Keyboard** (`IRQ1`, US QWERTY scancode decoder + ring buffer in `src/keyboard.c`)
- **Memory Management**:
  - **PMM (`src/pmm.c`)**: Parses the Multiboot memory map, reserves `< 1 MiB` and the loaded kernel image, and manages 4 KiB frames via a static bitmap with double-free and bounds guards.
  - **32-bit Paging (`src/paging.c`)**: Identity-maps the first 16 MiB (4 page tables), enables `CR0.PG`, provides `paging_virt_to_phys()`, and installs a `#PF` handler that decodes `CR2` and error code flags.
  - **Kernel Heap (`src/heap.c`)**: Freestanding first-fit coalescing allocator (`kmalloc`/`kfree`/`kfree_checked`) backed by contiguous PMM frames, 16-byte alignment, magic-canary corruption detection, and forward/backward coalescing.
- **Interactive Shell (`src/shell.c`)**: `help`, `mem`, `cpu`, `paging`, `ticks`, `uptime`, `heaptest`, `hexdump <addr> [len]`, `echo`, `clear`, `reboot`, and `halt` — usable via PS/2 keyboard or COM1 serial.
- **Verification Pipeline**:
  - Host-side unit tests for `fmt`, `pmm`, and `heap` compiled under `-fsanitize=address,undefined` (`make test`)
  - Multiboot v1 & ELF32 header validation (`make check`)
  - Headless QEMU serial boot test asserting `[BOOT_OK]` (`make boot-test`)
  - Automatic GitHub Pages deployment of the live `v86` WebAssembly demo

## Boot Flow

```mermaid
flowchart LR
    GRUB["GRUB (Multiboot v1)"] --> Boot["start (src/boot.s)\nClear BSS & Stack"]
    Boot --> IO["COM1 Serial + VGA"]
    IO --> GDT["GDT (Flat 4 GiB)"]
    GDT --> IDT["IDT + 8259 PIC\n(Spurious IRQ Filter)"]
    IDT --> Dev["PIT (100 Hz) + PS/2\n+ CPUID"]
    Dev --> PMM["PMM Bitmap\n(Multiboot mmap)"]
    PMM --> Paging["32-bit Paging\n(16 MiB Identity)"]
    Paging --> Heap["Kernel Heap\n(256 KiB Coalescing)"]
    Heap --> Test["Self-Tests\n[BOOT_OK]"]
    Test --> Shell["Interactive Shell"]
```

## Quick Start (Debian/Ubuntu)

```sh
sudo apt-get update
sudo apt-get install -y build-essential gcc-multilib binutils grub-pc-bin xorriso mtools qemu-system-x86
```

```sh
make test       # Host-side unit tests (ASan + UBSan)
make            # Build freestanding build/kernel.elf (-m32 -Wall -Wextra -Werror)
make check      # Validate Multiboot v1 header and ELF32 metadata
make iso        # Build bootable GRUB ISO (build/baremetal32.iso)
make boot-test  # Boot ISO headlessly in QEMU and assert [BOOT_OK] over COM1
make run        # Launch interactive QEMU window with serial stdio
```

## Project Layout

```text
.
├── .github/workflows/build.yml   # CI: unit tests, build, QEMU boot test, Pages deploy
├── docs/ARCHITECTURE.md          # Design rationale, memory map, and trade-offs
├── grub/grub.cfg                 # GRUB Multiboot v1 menu entry
├── include/                      # Public subsystem headers
├── scripts/boot_test.sh          # Headless QEMU serial assertion script
├── src/                          # Freestanding C11 + GNU assembly kernel sources
├── tests/                        # Host-side ASan/UBSan tests (fmt, pmm, heap)
├── web/index.html                # Live v86 WebAssembly browser emulator
├── linker.ld                     # ELF32 layout exporting kernel bounds
└── Makefile
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for memory layout, design trade-offs, and hardware assumptions.

## Roadmap

- [x] COM1 serial logging & headless QEMU CI verification
- [x] Host-side unit tests for `fmt`, `pmm`, and `heap` with ASan/UBSan
- [x] GDT, IDT, 8259 PIC remapping, spurious IRQ handling, and exception dumps
- [x] Multiboot memory map parser & 4 KiB physical page-frame allocator
- [x] 32-bit paging (`CR3`/`CR0.PG`) & `#PF` error decoder
- [x] Coalescing kernel heap (`kmalloc`/`kfree`)
- [x] CPUID detection, PIT timer, PS/2 keyboard, and interactive shell
- [x] Live interactive browser demo via `v86` on GitHub Pages
- [ ] Higher-half kernel mapping & demand-paged virtual memory manager
- [ ] Preemptive multitasking & round-robin scheduler
- [ ] Ring-3 user mode & ELF loader
