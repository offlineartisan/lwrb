# Flow Ledger: `MaJerle/lwrb` (`lwrb_find`)

## 1. Policy, License & Prior Gate
- **Upstream:** `MaJerle/lwrb` (`develop` @ `d962f5199329971ee36fbd97a50ec68817ed172c`, v3.4.0)
- **Effective license:** MIT (repo `LICENSE`, `lwrb/src/lwrb/lwrb.c`, `lwrb/src/include/lwrb/lwrb.h`, `lwrb/src/lwrb/lwrb_ex.c`). Non-copyleft.
- **AI policy:** None stated in `README.md`, `AUTHORS`, or `.github/`.
- **Issue-first rule:** None stated.
- **PR base branch & style:** `develop`; `.clang-format` enforced (`clang-format --dry-run --Werror`).
- **Open PR conflicts:** Only PR `#39` (docs `urllib3` bump). Zero conflicts.
- **Prior scout note (`scouts/lwrb.json`):** Scored `lwrb_write_ex` (`headroom=0.73`, already 2-piece `memcpy`) and explicitly noted `lwrb_find` as a naive byte-by-byte loop. Unlike `lwrb_move` (`LWRB_DEV`-gated), `lwrb_find` is unconditionally shipped in `lwrb/src/lwrb/lwrb.c` (`lwrb_core_SRCS`).

## 2. Proved Rattle Kernels (`rattle-opt`)
- `//base:lwrb_base` (`#![total]`, `0` axioms): `ring_match_at_base`, `lwrb_find_base` — exact byte-by-byte circular wrap search reference model with earliest-match (`hit` + `miss`) contract.
- `//opt:lwrb_opt` (`#![total]`, `0` axioms): `slice_eq_linear`, `ring_match_two_seg`, `find_byte_linear`, `lwrb_find_opt` — two-segment adaptive-anchor ring search proving the exact same earliest-match (`hit` + `miss`) contract.
- `//:lwrb_bridge` + `//:liblwrb_rattle.so`: built cleanly (`0` axioms, `0` `ud2` traps in `lwrb_rattle_find_*`, `0` duplicates in `dup_scan.py`).
- **Rattle planted-bug check:** inverting `buf[other_pos] == other_byte` -> `!=` rejected by `bazel test --nocache_test_results //opt:lwrb_opt_test`.

## 3. Native Backport (`opt-lwrb-find` @ `ab8e69e`)
- Touched files: `lwrb/src/lwrb/lwrb.c`, `tests/test_basic/test_basic.c` (zero `rattle_opt/` files).
- **Direct FFI parity (GCC `-O3` & Clang `-O3`, `-fno-fast-math -ffp-contract=off`):** `PARITY_OK: 24942 cases verified (C lwrb_find == independent ref == rattle_base == rattle_opt)`.
- **Upstream test suite & sanitizers:**
  - GCC `-O3` default (C11 atomics): PASS
  - Clang `-O3` default (C11 atomics): PASS
  - GCC `-O3 -DLWRB_DISABLE_ATOMIC`: PASS
  - GCC `-O2 -g -fsanitize=address,undefined`: PASS
  - `clang-format --dry-run --Werror`: PASS
- **Cross-architecture checks:**
  - `aarch64-linux-musl` (`zig cc -O3` + `qemu-aarch64-static`): **run — PASS**
  - `arm-linux-musleabi` (`zig cc -O3` + `qemu-arm-static`): **run — PASS**
  - `thumb-freestanding-eabi` (Cortex-M0): **not tested** (`lwrb.h:39` requires libc `<string.h>`)
- **Native planted-bug checks (all 3 caught by `LwLibPROJECT`):**
  - `other_byte` equality inverted -> RED
  - `part2` `memcmp` bypassed -> RED
  - `anchor_pos` offset corrupted -> RED

## 4. Pinned CPU-0 Measurements & Cost
Host: AMD Ryzen 9 7900X3D (x86-64 Linux), pinned CPU-0 (`taskset -c 0`), 25-round medians, default C11 atomic build (`-O3`).

| Workload | GCC Upstream | GCC Backport | GCC Speedup | Clang Upstream | Clang Backport | Clang Speedup | Rattle Base | Rattle Opt |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tiny8_hit0_len3` | 6.0 ns | 10.1 ns | 0.59× | 5.8 ns | 6.0 ns | 0.97× | 21.0 ns | 25.2 ns |
| `tiny8_hit5_wrap_len3` | 11.4 ns | 10.7 ns | 1.07× | 11.4 ns | 8.6 ns | 1.33× | 22.8 ns | 29.0 ns |
| `small64_crlf_end` | 81.5 ns | 15.2 ns | **5.36×** | 74.9 ns | 14.5 ns | **5.17×** | 68.0 ns | 42.4 ns |
| `med256_crlf_wrapped` | 302.7 ns | 17.8 ns | **17.01×** | 311.9 ns | 17.2 ns | **18.13×** | 213.0 ns | 75.9 ns |
| `med1024_at_ok_wrapped` | 1123.3 ns | 26.9 ns | **41.76×** | 1150.7 ns | 27.0 ns | **42.62×** | 760.7 ns | 232.7 ns |
| `large4096_crlf_wrap` | 4541.9 ns | 41.6 ns | **109.18×** | 5155.5 ns | 39.8 ns | **129.54×** | 3176.3 ns | 920.8 ns |
| `large4096_miss_len4` | 4695.1 ns | 41.6 ns | **112.86×** | 7094.4 ns | 43.3 ns | **163.84×** | 3527.2 ns | 980.4 ns |
| `large4096_1byte_wrap` | 4630.7 ns | 39.4 ns | **117.53×** | 5989.6 ns | 41.3 ns | **145.03×** | 3328.6 ns | 938.0 ns |
| `large4096_span_wrap` | 1730.9 ns | 25.6 ns | **67.61×** | 3066.0 ns | 26.6 ns | **115.26×** | 1496.4 ns | 281.4 ns |
| `large4096_false_pfx` | 10239.5 ns | 43.2 ns | **237.03×** | 12407.3 ns | 32.6 ns | **380.59×** | 8753.8 ns | 926.7 ns |

### Cost
- **Stack (`gcc -O3 -fstack-usage`):** `lwrb_find` 40 B → 160 B (+120 B, static, zero heap allocation).
- **Linked code size (minimal caller):** `text` 5568 B → 6742 B (+1174 B).
- **New external symbols (`nm -u`):** `memchr`, `memcmp` (standard `<string.h>`, already included by `lwrb.h`).
- **Maintenance:** +150 / -22 lines across 2 files (`lwrb.c` and `test_basic.c`).
