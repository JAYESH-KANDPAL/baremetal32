# BareMetal32 Architecture & Design Notes

This document summarizes the key engineering decisions, memory layout, and hardware assumptions in BareMetal32.

## 1. Memory Layout & Linker Script (`linker.ld`)

- The kernel is linked at physical address `0x00100000` (1 MiB), keeping low memory (`< 1 MiB`) untouched for BIOS structures, the VGA text buffer (`0xB8000`), and legacy MMIO.
- `.multiboot` is placed first so GRUB finds the Multiboot v1 header within the first 8 KiB of the image.
- `linker.ld` exports `__kernel_start`, `__bss_start`, `__bss_end`, and `__kernel_end` so `src/boot.s` zeros `.bss` and `src/pmm.c` reserves the kernel image.

## 2. Bootstrapping & Freestanding ABI (`src/boot.s`)

- `start` disables interrupts (`cli`), clears the direction flag (`cld`), preserves GRUB's Multiboot magic (`%eax`) and `multiboot_info_t *` (`%ebx`), zeros `.bss`, aligns `%esp` to 16 bytes, and calls `kmain(magic, mbi)`.
- No `libgcc` runtime is linked; 64-bit integer division is avoided in 32-bit freestanding code, and `src/string.c` supplies `memset`/`memcpy`/`memmove`/`memcmp` so GCC `-O2` optimizations link cleanly.

## 3. Segmentation, Interrupts & Spurious IRQs (`src/gdt.c`, `src/idt.c`)

- **GDT**: Flat 4 GiB segments for ring 0 code (`0x08`), ring 0 data (`0x10`), ring 3 code (`0x18`), and ring 3 data (`0x20`). `gdt_flush` reloads segment registers and updates `CS` with a far jump.
- **IDT & 8259 PIC**: The dual PICs are remapped from vectors `0..15` to `32..47` so hardware IRQs never collide with x86 CPU exceptions (`0..31`).
- **Spurious IRQ Filtering**: Vectors 39 (`IRQ7`) and 47 (`IRQ15`) read the PIC In-Service Register (`OCW3 = 0x0B`) before acknowledging to avoid handling electrical glitches as real interrupts.

## 4. Physical Memory, Paging & Kernel Heap (`src/pmm.c`, `src/paging.c`, `src/heap.c`)

- **PMM**: Static bitmap (`PMM_MAX_FRAMES = 131072`, covering up to 512 MiB in 4 KiB frames). Frees `MULTIBOOT_MEMORY_AVAILABLE` regions from the Multiboot memory map, then re-marks `< 1 MiB` and `[__kernel_start, __kernel_end)` as used. Validates alignment, bounds, kernel-range protection, and double-free attempts.
- **Paging**: 4 KiB-aligned page directory and 4 page tables identity-mapping `0x00000000..0x01000000` (16 MiB). Enables `CR0.PG`, installs a `#PF` (vector 14) handler that decodes `CR2` and error code flags, and provides `paging_virt_to_phys()`.
- **Kernel Heap**: Hardware-independent first-fit coalescing allocator initialized over a verified contiguous run of PMM frames (256 KiB default). Every block header carries a state magic (`KHEA`/`KFRE`), enforces 16-byte payload alignment, rejects invalid pointers and double-frees, and coalesces forward and backward on free.

## 5. Verification Strategy & Live Demo

- **Host Unit Tests**: Hardware-independent modules (`src/fmt.c`, `src/pmm.c`, `src/heap.c`, `src/string.c`) are compiled natively and tested under AddressSanitizer and UndefinedBehaviorSanitizer (`make test`).
- **End-to-End Boot Test**: CI builds `build/baremetal32.iso`, boots it headlessly in `qemu-system-i386`, and asserts `[BOOT_OK] BareMetal32 self-tests passed` over COM1.
- **Live Browser Demo**: On pushes to `main`, GitHub Actions packages `web/index.html` and the freshly built `baremetal32.iso` and deploys them to GitHub Pages running in `v86` (x86-to-WebAssembly).
