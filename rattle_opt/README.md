# Circular byte search

Both Rattle searches specify the earliest logical match or a miss. The optimized model uses an adaptive anchor. The proposed C code instead skips ahead from the mismatching byte. Its correctness relies on native comparisons, including wraparound and overlapping matches.

Use the Rattle toolchain with `RATTLE_DSP` set to the checkout. The reference run used revision 2bf953f98f2ade10b7aca31f5a43814709d453fe. The proof branch contains upstream C by default. To run the harness against the proposed change, first restore the C source from the topic branch.

```sh
git restore --source=origin/perf/find-skip -- lwrb/src/lwrb/lwrb.c
bash rattle_opt/scripts/check.sh
gcc -std=c11 -O2 -fsanitize=address,undefined -Ilwrb/src/include rattle_opt/harness/random.c lwrb/src/lwrb/lwrb.c -o compare
./compare
gcc -std=c11 -O3 -fstack-usage -Ilwrb/src/include rattle_opt/harness/lbench.c lwrb/src/lwrb/lwrb.c -o bench
taskset -c 8 ./bench
```

The benchmark reports median process CPU nanoseconds per search over 25 rounds. Compare with the same command using the source from d962f51.
