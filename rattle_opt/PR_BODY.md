> **AI disclosure:** AI agents wrote this patch, its tests and this description, working under my direction.

Callers using `lwrb_find` to find delimiters or tokens in a ring buffer run 5.4x to 117x faster on 64 B to 4096 B buffers. Measured on x86-64 Linux with GCC `-O3` in the default C11 atomic build.

## What users get

Measured on an AMD Ryzen 9 7900X3D (x86-64 Linux, pinned to CPU-0 with `taskset -c 0`). Timings are 25-round medians against `develop` (`d962f51`) in the default C11 atomic build (`-std=c11 -O3 -fno-fast-math`).

| Case | GCC pre | GCC post | Ratio | Clang pre | Clang post | Ratio |
|---|---:|---:|---:|---:|---:|---:|
| 8 B hit@0 | 6.0 ns | 10.1 ns | 0.59x | 5.8 ns | 6.0 ns | 0.97x |
| 8 B wrap | 11.4 ns | 10.7 ns | 1.07x | 11.4 ns | 8.6 ns | 1.33x |
| 64 B CRLF | 81.5 ns | 15.2 ns | 5.36x | 74.9 ns | 14.5 ns | 5.17x |
| 256 B CRLF | 302.7 ns | 17.8 ns | 17.01x | 311.9 ns | 17.2 ns | 18.13x |
| 1024 B OK | 1123.3 ns | 26.9 ns | 41.76x | 1150.7 ns | 27.0 ns | 42.62x |
| 4096 B CRLF | 4541.9 ns | 41.6 ns | 109.18x | 5155.5 ns | 39.8 ns | 129.54x |
| 4096 B miss | 4695.1 ns | 41.6 ns | 112.86x | 7094.4 ns | 43.3 ns | 163.84x |
| 4096 B 1B | 4630.7 ns | 39.4 ns | 117.53x | 5989.6 ns | 41.3 ns | 145.03x |
| 4096 B span | 1730.9 ns | 25.6 ns | 67.61x | 3066.0 ns | 26.6 ns | 115.26x |
| 4096 B AAAB | 10239.5 ns | 43.2 ns | 237.03x | 12407.3 ns | 32.6 ns | 380.59x |

Callers who do not call `lwrb_find` see no change. Tiny 8 B searches that match at offset 0 add 4.1 ns under GCC `-O3` when not inlined. Clang stays flat (5.8 ns vs 6.0 ns).

Cost on GCC `-O3` (x86-64 Linux):
- Stack frame (`gcc -O3 -fstack-usage`): `lwrb_find` grows from 40 B to 160 B static, with zero heap allocation.
- Linked code size (`size` on a minimal caller): `.text` grows from 5568 B to 6742 B (+1174 B).
- External symbols (`nm -u`): adds `memchr` and `memcmp` from `<string.h>`, already included by `lwrb.h`.
- Diff size: +150 / -22 lines across `lwrb/src/lwrb/lwrb.c` and `tests/test_basic/test_basic.c`.

## What changed

- `lwrb/src/lwrb/lwrb.c`:
  - Added `BUF_MEMCHR` (`memchr`) and `BUF_MEMCMP` (`memcmp`) next to `BUF_MEMSET` and `BUF_MEMCPY`.
  - Kept the same `lwrb_get_full` plus relaxed `r_ptr` snapshot, arbitrary non-power-of-2 `buff->size` support, and overflow checks.
  - For `search_len >= 16`, replaced the byte-by-byte circular loop with a two-segment `BUF_MEMCHR` scan, an adaptive last-byte anchor, an inline opposite-end byte check, and a two-segment `BUF_MEMCMP`.
  - Kept a tight inline loop for `search_len < 16` to avoid libc call overhead on small buffers.
  - `lwrb_find` builds unconditionally into the default `lwrb` library target.
- `tests/test_basic/test_basic.c`:
  - Added tests for wrap-spanning matches, second-segment mismatches, repeated-prefix anchors, `start_offset` resumption, and 1-byte/2-byte wrapped needles.

## Testing

> **Parity scope:** Exact output parity here means our tests found no differences on x86-64 Linux (GCC and Clang) and emulated ARM64/ARM32 Linux (`zig cc` + QEMU), with the flags listed below. We have not tested other architectures.

- Upstream suite (`tests/test_basic`, `LwLibPROJECT`): passed with GCC `-O3`, Clang `-O3`, GCC `-O3 -DLWRB_DISABLE_ATOMIC`, and GCC `-O2 -g -fsanitize=address,undefined` (all run).
- Formatting: `clang-format --dry-run --Werror lwrb/src/lwrb/lwrb.c tests/test_basic/test_basic.c` passed.
- Cross-arch: `zig cc -target aarch64-linux-musl -O3` on `qemu-aarch64-static` (run, passed) and `arm-linux-musleabi` on `qemu-arm-static` (run, passed). Cortex-M0 bare-metal was not tested.
- Parity: 24,942 exhaustive and randomized cases (prime sizes 2..4097, all `r_ptr` and `start_offset`) matched unmodified `lwrb_find` and an independent flattened reference with zero differences.
- Planted-bug checks: inverting the opposite-end check, bypassing the second-segment `BUF_MEMCMP`, and dropping `anchor_idx` from `anchor_pos` each failed `LwLibPROJECT`.

## Proof

> **Proof scope:** the proofs cover our separate Rattle kernels, not this patch.

Our separate Rattle kernels (`lwrb_base::lwrb_find_base` and `lwrb_opt::lwrb_find_opt`) prove that the two-segment adaptive-anchor search returns the exact same earliest match (or `None`) as the circular reference across all valid inputs (0 axioms). Check locally with `bazel test //base:lwrb_base_test //opt:lwrb_opt_test`. The separate proof branch (`rattle-opt`) is local and not published.
