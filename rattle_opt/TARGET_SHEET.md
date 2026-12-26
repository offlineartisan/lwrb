# Target Sheet: `MaJerle/lwrb` (`lwrb_find`)

## 1. Repository & Upstream Policy
- **Upstream URL:** `https://github.com/MaJerle/lwrb`
- **Local checkout:** `~/scratch/frontier-next25/lwrb` (`develop` @ `d962f5199329971ee36fbd97a50ec68817ed172c`, v3.4.0)
- **License & Copyleft Boundary:**
  - Root `LICENSE`: **MIT** (Copyright 2026 Tilen MAJERLE).
  - Target source files `lwrb/src/lwrb/lwrb.c` and `lwrb/src/include/lwrb/lwrb.h`: **MIT** license header in every file.
  - Optional/dev file `lwrb/src/lwrb/lwrb_ex.c`: **MIT** (untouched by our PR).
  - Verdict: **Permissive only (`MIT`)**, zero copyleft files or flags.
- **PR Base Branch:** `develop` (per `README.md:135` and `.github/workflows/build-and-test.yml`).
- **AI Policy:** None stated in `README.md`, `AUTHORS`, or `.github/`.
- **Issue-first rule:** None stated.
- **Formatting & Warning Gates:**
  - `.clang-format` + `.clang-tidy` at repo root (`README.md:134`: follow MaJerle C style & `clang-format`).
  - `tests/CMakeLists.txt`: GCC `-Wall -Wextra -Wpedantic`, CMake Ninja + `ctest` (`.github/workflows/build-and-test.yml`).
- **Coding Conventions:**
  - C11 `<stdatomic.h>` (optional `LWRB_DISABLE_ATOMIC`), `lwrb_sz_t` (`unsigned long`), `uint8_t` boolean returns (`1` / `0`), `BUF_MEMSET`/`BUF_MEMCPY`/`BUF_MEMCHR`/`BUF_MEMCMP` macros in `lwrb.c`, Doxygen comments, 4-space indentation, K&R braces.
- **Work in flight (open PRs):**
  - Only PR `#39` (*"Bump urllib3 from 1.26.18 to 1.26.19 in /docs"*). Zero conflicts with `lwrb.c` or `tests/`.

## 2. Intended Execution Environments & Build Matrix
| Target / Preset | Hot-Path Backend | Compiler / Arch | Default FP Contraction | Stack Constraints | Verification Method |
|---|---|---|---|---|---|
| Default Linux x86-64 Release | `lwrb` (`lwrb.c`) C11 atomics + libc `<string.h>` | GCC / Clang x86-64 (`-O3`, `-Wall -Wextra -Wpedantic`) | N/A (exact integer/byte) | Small embedded-safe stack (<128 B) | Native (`cmake` + `ctest` + ASan/UBSan + FFI) |
| `LWRB_DISABLE_ATOMIC` | `lwrb` (`lwrb.c`) non-atomic plain indices | GCC / Clang x86-64 | N/A | Small stack (<128 B) | Native (`-DLWRB_DISABLE_ATOMIC`) |
| ARM64 Linux (cross) | `lwrb` (`lwrb.c`) | `zig cc -target aarch64-linux-musl -O3` | N/A | Small stack | Emulated (`qemu-aarch64-static`) |
| 32-bit ARM / Cortex-M0 | `lwrb` (`lwrb.c`) | `zig cc -target arm-linux-musleabi` / `thumb-freestanding-eabi` | N/A | Tight MCU SRAM | Run (`qemu-arm-static`) / Compiled only (`thumb-freestanding-eabi`) |

## 3. Configuration Options
| Option | Default | Effect on Output | Effect on Speed / Memory | Upstream Tests |
|---|---|---|---|---|
| `LWRB_DISABLE_ATOMIC` | OFF (C11 `<stdatomic.h>` ON) | Identical single-thread; removes cross-thread ordering | Removes atomic ops on bare-metal single-core | Default OFF; we test both OFF and ON |
| `LWRB_DEV` | OFF in library (`ON` in `tests/CMakeLists.txt`) | Enables `lwrb_ex.c` (`lwrb_overwrite`, `lwrb_move`) | None on `lwrb_find` | Built ON in `tests/test_basic` |

## 4. Shipped-Build Impact Truth Table
- `lwrb/src/lwrb/lwrb.c` (`lwrb_find`, lines 794–839) is **unconditionally compiled into the shipped default `lwrb` static/object library** (`lwrb_core_SRCS` in `lwrb/library.cmake:17-19`) and exposed in public header `lwrb/src/include/lwrb/lwrb.h:165`.
- Every downstream user of `lwrb_find` (UART/DMA framing, AT-command parsing, delimiter search) executes this code directly; no alternate backend bypasses it.

## 5. Numerical & Concurrency Contract
- **Regime A (Exact integer / byte equality, 0 drift):**
  - Given snapshot `(full, buff_r_ptr)` and valid `(buff, needle, len > 0, found_idx)`:
    - Returns `1` and writes `*found_idx = idx` iff `idx` is the **smallest** offset in `[start_offset, full - len]` where `buff->buff[(buff_r_ptr + idx + j) % buff->size] == needle[j]` for all `0 <= j < len`.
    - Returns `0` and writes `*found_idx = 0` otherwise (including invalid pointers, `len == 0`, `start_offset > full`, or `len > full - start_offset` without unsigned overflow).
  - **Two references:** (1) Unmodified upstream `lwrb_find` (compatibility oracle) and (2) independent flattened-buffer naive reference search (accuracy oracle).
  - **Concurrency invariant:** Read-context only; preserves the exact single `lwrb_get_full(buff)` + relaxed `buff->r_ptr` snapshot and makes zero modifications to `r_ptr`, `w_ptr`, or buffer bytes. Preserves arbitrary non-power-of-2 `buff->size`.

## 6. Stack Frame Budget
- Embedded MCU target: keep `lwrb_find` stack frame strictly minimal (baseline `~64–80 B`, hard ceiling `< 256 B`, zero heap allocation, zero VLA). Verified via `gcc -O3 -fstack-usage`.

## 7. Role of Rattle on Each Target
- **x86-64 Linux (`rattle-opt`):** Standalone proved Rattle crates (`//base:lwrb_base`, `//opt:lwrb_opt`, `//:lwrb_bridge` -> `liblwrb_rattle.so`, `#![total]`, `0` axioms) verifying exact functional equivalence of two-segment adaptive-anchor search vs byte-by-byte circular wrap search.
- **All shipped targets (x86-64, ARM64, ARM32, Cortex-M):** Clean C11 native backport in `lwrb/src/lwrb/lwrb.c` with zero Rattle dependencies.
