# Nought Binary Search Tree: code

Implementations, tests and benchmarks of the paper *Nought Binary Search
Tree*.

Archived in Zenodo: https://doi.org/10.5281/zenodo.25280701 (MIT
license, see `LICENSE`; the files in `third_party/` keep their own
licenses).

## Layout

The LaTeX source of the paper is kept in a separate (Overleaf) git
repository, which is expected in the directory `overleaf/` of this
repository and is ignored by it:

    git clone git@github.com:LuisRusso/nought-bst.git
    cd nought-bst
    git clone <Overleaf project git URL> overleaf

`make figures` and `analyze.py` write the figures and the tables of
the paper into `overleaf/figures` and `overleaf/data`. The raw
results of the experiments are in `code/results`.

## Structures

| File | Structure |
| --- | --- |
| `indirection.c` | Indirection tree (IT): weight balanced BST over small sorted arrays |
| `clrs.c` | 0BST: arrays of size 2^i (CLRS Problem 17-2) with the three sentinel deletions |
| `clrs.c` with `-DHYBRID` | Hybrid 0BST (H0BST): the levels below `mp` are kept in a splay tree |
| `splay.c` | Top-down splay tree (baseline and top of the H0BST) |
| `dict_rb.c` | Red-black tree in C, FreeBSD `<sys/tree.h>` (baseline) |
| `dict_sorted.c` | Sorted array (baseline) |
| `dict_cpp.cpp` | `std::set` and `tlx::btree_set` (baselines, 64 bits only) |

Common code: `key.h` (key types and sentinels), `key.c` (binary
searches), `alloc.c` (allocation accounting), `pool.c` (node pools),
`dict.h` (interface used by the tests and benchmarks; one adapter
`dict_*.c` per structure).

The key type is chosen at compile time: `-DKEY_FRACTION` (default),
`-DKEY_U32` or `-DKEY_U64`. The nested functions of gcc are used in
`clrs.c` and `splay.c`, so the code must be compiled with gcc.

## Building and testing

    make               # 64-bit programs in bin64/, and the drivers clrs, hybrid, indirection
    make test          # randomized differential tests (810 runs)
    make valgrind      # the tests under valgrind memcheck
    make bits32        # 32-bit programs in bin32/ (needs gcc -m32 / gcc-multilib)
    make test32
    make figures       # TikZ figures of the paper, written to ../overleaf/figures

`bits32` uses `CC32 = gcc -m32` by default. The results in the paper were
obtained on a machine without 32-bit libraries, with `CC32` set to a
wrapper that links statically against musl libc (see the paper).

## Running the experiments

    ./run_experiments.sh                 # everything (a few hours)
    ./run_experiments.sh scaling cache   # selected experiments
    python3 analyze.py results ../overleaf/data

Environment variables: `REPS` (repetitions, default 3), `NMAXLOG`
(largest n is 2^NMAXLOG, default 24), `BIN`, `BIN32`, `BIN64M`.

Each benchmark program (`binXX/bench-STRUCT-KEY`) prints one CSV line per
phase (insert, find+, find-, churn, delete, drain) with the time per
operation and the memory at the end of the phase:

    ./bin64/bench-clrs-fraction header
    ./bin64/bench-clrs-fraction n=1048576 r=0.1
    ./bin64/bench-ind-u64 n=1048576 t=64 alpha=0.25   # alpha=0: calibrated
    ./bin64/bench-hyb-u32 n=1048576 c=2 r=0.01

Cache misses are reported directly when `perf_event_open` is available.
Otherwise `run_experiments.sh cache` runs the benchmark under cachegrind,
instrumenting a single phase (`cg=PHASE`).

## Command line drivers

`clrs`, `hybrid` and `indirection` read commands from the standard input:
`I k` insert, `D k` delete, `Q k` query, `P` print, `S` print TikZ,
`C` check invariants, `F file` / `U` redirect the output, `R r` set the
purge ratio, `X` exit. The inputs of the figures are in `inputs/`.

## Third party code

* `third_party/tlx`: tlx library by Timo Bingmann (Boost Software License),
  only the B+-tree headers are used.
* `third_party/bsd/tree.h`: FreeBSD `<sys/tree.h>` (BSD-2-Clause), with
  the include of `<sys/cdefs.h>` commented out.
