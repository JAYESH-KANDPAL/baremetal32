# BareMetal32 Architecture & Design Notes

This document summarizes the key design choices and hardware assumptions in BareMetal32.

## 1. Memory Layout & Linker Script (`linker.ld`)

- The kernel is linked at physical address `0x00100000` (1 MiB), leaving low memory (`< 1 MiB`) untouched for BIOS data structures, the VGA text buffer (`0xB8000`), and legacy memory-mapped I/O.
- `.multiboot` is placed first so GRUB finds the Multiboot v1 header within the first 8 KiB of the image.
- `linker.ld` exports `__kernel_start`, `__bss_start`, `__bss_end`, and `__kernel_end` so `src/boot.s` can zero `.bss` and `src/pmm.c` can reserve the loaded kernel image.

## 2. Bootstrapping & ABI (`src/boot.s`)

- `start` disables interrupts (`cli`), clears the direction flag (`cld`), preserves GRUB's Multiboot magic (`%eax`) and `multiboot_info_t *` (`%ebx`), zeros `.bss`, aligns `%esp` to 16 bytes, and calls `kmain(magic, mbi)`.
- No `libgcc` runtime is linked; 64-bit integer division is avoided in 32-bit freestanding code, and `src/string.c` supplies `memset`/`memcpy`/`memmove` so GCC `-O2` optimizations link cleanly.

## 3. Segmentation & Interrupts (`src/gdt.c`, `src/idt.c`)

- **GDT**: Flat 4 GiB segments for ring 0 code (`0x08`), ring 0 data (`0x10`), ring 3 code (`0x18`), and ring 3 data (`0x20`). `gdt_flush` reloads segment registers and updates `CS` with a far jump.
- **IDT & PIC**: The dual 8259 PICs are remapped from vectors `0..15` to `32..47` so hardware IRQs never collide with x86 CPU exceptions (`0..31`).
- Unhandled CPU exceptions print a diagnostic register dump (`EIP`, `CS`, `EFLAGS`, `EAX..EDI`, `err_code`) to both VGA and COM1 before halting.

## 4. Physical Memory Manager (`src/pmm.c`)

- Uses a static bitmap (`PMM_MAX_FRAMES = 131072`, covering up to 512 MiB of physical RAM in 4 KiB frames) stored in `.bss` so allocation requires no dynamic heap.
- `pmm_init()` marks all frames used, frees `MULTIBOOT_MEMORY_AVAILABLE` regions from the Multiboot memory map, and re-marks low memory (`< 1 MiB`) and `[__kernel_start, __kernel_end)` as used.
- `pmm_free_frame()` validates 4 KiB alignment, bounds, kernel-range protection, and double-free attempts.

## 5. Testability

- Hardware-independent subsystems (`src/fmt.c`, `src/pmm.c`, `src/string.c`) are compiled and tested natively on the host under AddressSanitizer and UndefinedBehaviorSanitizer (`make test`).
- End-to-end boot and runtime invariants are verified in CI by booting `build/baremetal32.iso` in `qemu-system-i386` and asserting `[BOOT_OK] BareMetal32 self-tests passed` on COM1 serial output.
