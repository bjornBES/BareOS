# BareOS Conventions

Living document. If a rule below stops matching reality, fix the rule, don't
just violate it quietly. Anything not covered here: match the nearest
existing file, then add the rule.

## 1. File naming and header ownership

- 1.1: Arch contract functions shall only be declared in `include/asm/**/*_arch.h` files (e.g. `include/asm/mmu_arch.h`).
  - 1.1.1: This rule only applies to header files.
  - 1.1.2: An arch contract function is a function called by generic code whose implementation depends on arch-specific mechanisms (e.g. Paging on x86).
  - 1.1.3: Only header files that contain arch contract functions shall be in `include/asm/`.
- 1.2: Arch-specific implementation (c source files or assembly source files) shall only be defined in `arch/<arch>/`.
- 1.3: System calls shall be defined in a generic source file with the postfix `_sys.<ext>`.
- 1.4: Each source file shall describe what it implements (e.g. `device_registry.c` implements functions to register, get, put, release and delete devices).
- 1.5: Assembly source files shall have the postfix `_asm.<ext>` (e.g. `isr_asm.asm` for x86).
- 1.6: Types shall be declared in header files separate from the main one
  - 1.6.1: The header file may be called `core_<main header>_types.h` for declaring all the core types in a subsystem that cross into other subsystems.
  - 1.6.2: The header file may be called `<main header>_t.h` for declaring private types used in the given subsystem.

## 2. Code and naming conventions

- 2.1: Headers shall use `#pragma once` as the header guard instead of `#ifndef`/`#define`/`#endif` guards.
- 2.2: Function names should describe what the function does (e.g. `mmu_arch_map_page` maps a virtual address to a physical frame).
- 2.3: Internal kernel functions shall be tagged with `INTERNAL` before the return type (e.g. `INTERNAL status_t irq_get_action`).
  - 2.3.1: `INTERNAL` is a tag that marks a function as only called within its own source file, and it shall expand to `static`.
  - 2.3.2: Internal kernel functions shall not be declared in any header file.
  - 2.3.3: Internal kernel functions may use their subsystem's prefix.
- 2.4: Kernel functions that return a status shall use `status_t`.
  - 2.4.1: Kernel functions that return a status shall either return `KERRNO_SUCCESS` (0) for success or return a positive kerrno code value for failure.
  - 2.4.2: Non-internal kernel functions shall return a `status_t` type, unless 2.4.3 applies.
  - 2.4.3: A kernel function may return a type other than `status_t` if it is a wrapper around a function that returns `status_t`. The wrapper shall check the `status_t` and translate it to its own return type (e.g. `kmalloc` calls `allocator_malloc(size_t size, void **ret)` and returns `NULL` if the status is above `KERRNO_SUCCESS`, otherwise `ret`).
  - 2.4.4: Internal kernel functions may return a `status_t` type.
- 2.5: x86 assembly shall be written using the Intel syntax.
