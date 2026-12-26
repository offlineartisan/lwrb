#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
RO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
RATTLE_DSP="${RATTLE_DSP:-$HOME/rattle}"
CACHE="${RATTLE_BAZEL_DISK_CACHE:-$HOME/.cache/rattle-bazel-disk-cache}"
BAZEL_EXTRA=()
if [ -f "$RATTLE_DSP/rattle/user.bazelrc" ]; then
  BAZEL_EXTRA+=(--bazelrc="$RATTLE_DSP/rattle/user.bazelrc")
fi

cd "$RO_DIR"
bazel "${BAZEL_EXTRA[@]}" test --disk_cache="$CACHE" \
  --override_module=rattle="$RATTLE_DSP/rattle" \
  --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
  @rattle_dsp_proofs//dsp_core:dsp_core_test //base:lwrb_base_test //opt:lwrb_opt_test
bazel "${BAZEL_EXTRA[@]}" build --disk_cache="$CACHE" \
  --override_module=rattle="$RATTLE_DSP/rattle" \
  --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
  //:lwrb_bridge //:liblwrb_rattle.so
mkdir -p build
cp -f bazel-bin/liblwrb_rattle.so build/
gcc -std=c11 -O3 -fno-fast-math -ffp-contract=off -Wall -Wextra -Wpedantic \
  -I../lwrb/src/include -Iinclude \
  harness/test_rattle_ffi.c ../lwrb/src/lwrb/lwrb.c \
  -Lbuild -Wl,-rpath,"$RO_DIR/build" -llwrb_rattle -o build/test_rattle_ffi
./build/test_rattle_ffi
