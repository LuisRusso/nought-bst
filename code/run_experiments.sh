#!/bin/bash
# Runs the experiments of the paper. Results are appended to results/*.csv
#
# Usage: ./run_experiments.sh [experiment ...]
#   scaling   all structures, fraction keys, n = 2^16 .. 2^NMAXLOG
#   keys      all structures, n = 2^22, keys u32, u64 and fraction
#   tsweep    indirection tree, varying the threshold t
#   rsweep    0BST and hybrid 0BST, varying the purge ratio r
#   csweep    hybrid 0BST, varying c (the first array level mp)
#   alloc     effect of a fixed mmap threshold of glibc
#   width     32-bit versus 64-bit pointers (needs bin32/ and bin64m/)
#   cache     cache misses per operation, with cachegrind when the
#             hardware counters are not available
# Without arguments every experiment is run.
#
# Environment: REPS (default 3), NMAXLOG (default 24), BIN (bin64),
#              BIN32 (bin32), BIN64M (bin64m, 64-bit build with the same
#              allocator as bin32, optional)

REPS=${REPS:-3}
NMAXLOG=${NMAXLOG:-24}
BIN=${BIN:-bin64}
BIN32=${BIN32:-bin32}
BIN64M=${BIN64M:-bin64m}
OUT=${OUT:-results}
mkdir -p $OUT

ALL="ind clrs hyb splay rb stdset tlx"
EXPS=${*:-"scaling scalingm1 keys tsweep rsweep csweep alloc width cache"}

cgtotals() { # cachegrind totals: instructions, D1 misses, LL misses
  cg_annotate "$1" 2>/dev/null | grep "PROGRAM TOTALS" | \
    sed -e 's/[(][^)]*[)]//g' -e 's/,//g' | awk '{print $1 "," $5+$8 "," $6+$9}'
}

csv() { # file: writes the header if the file does not exist
  [ -s $1 ] || $BIN/bench-ind-fraction header > $1
}

bench() { # file binary args...
  local f=$1; shift
  for rep in $(seq 1 $REPS); do
    "$@" seed=$rep >> $f || echo "ERROR: $* seed=$rep" >&2
  done
}

for e in $EXPS; do
  case $e in
  scaling)
    f=$OUT/scaling.csv; csv $f
    for lg in $(seq 16 2 $NMAXLOG); do
      n=$((1<<lg))
      for s in $ALL; do bench $f $BIN/bench-$s-fraction n=$n; done
      [ $lg -le 18 ] && bench $f $BIN/bench-sorted-fraction n=$n
    done ;;
  scalingm1)
    # The 0BST and the H0BST with n = 2^k - 1, the worst case of the search,
    # where every level is non-empty (with n = 2^k there is a single array)
    f=$OUT/scaling.csv; csv $f
    for lg in $(seq 16 2 $NMAXLOG); do
      n=$(((1<<lg)-1))
      for s in clrs hyb; do bench $f $BIN/bench-$s-fraction n=$n; done
    done ;;
  keys)
    f=$OUT/keys.csv; csv $f
    for k in u32 u64 fraction; do
      for s in $ALL; do bench $f $BIN/bench-$s-$k n=$(((1<<22)-1)); done
    done ;;
  tsweep)
    f=$OUT/tsweep.csv; csv $f
    for t in 8 16 32 41 64 128 256 512 1024; do
      bench $f $BIN/bench-ind-fraction n=$(((1<<22)-1)) t=$t alpha=0
      bench $f $BIN/bench-ind-fraction n=$(((1<<22)-1)) t=$t alpha=0.25
    done ;;
  rsweep)
    f=$OUT/rsweep.csv; csv $f
    # 1/log^2 n for n = 2^22 is 0.00207
    for r in 0.5 0.25 0.1 0.05 0.02 0.01 0.00207; do
      bench $f $BIN/bench-clrs-fraction n=$(((1<<22)-1)) r=$r
      bench $f $BIN/bench-hyb-fraction n=$(((1<<22)-1)) r=$r
    done ;;
  csweep)
    f=$OUT/csweep.csv; csv $f
    for c in 0.5 0.75 1 1.5 2 2.5 3 4; do
      bench $f $BIN/bench-hyb-fraction n=$(((1<<22)-1)) c=$c
    done ;;
  alloc)
    # Fixed mmap threshold (128 KiB) versus the dynamic threshold of glibc
    f=$OUT/alloc.csv; csv $f
    for s in ind clrs hyb tlx; do
      bench $f $BIN/bench-$s-fraction n=$(((1<<22)-1))
      bench $f $BIN/bench-$s-fraction n=$(((1<<22)-1)) mmap=131072
    done ;;
  width)
    f=$OUT/width.csv; csv $f
    for k in u32 fraction; do
      for s in ind clrs hyb splay rb; do
        bench $f $BIN32/bench-$s-$k n=$(((1<<22)-1))
        [ -x $BIN64M/bench-$s-$k ] && bench $f $BIN64M/bench-$s-$k n=$(((1<<22)-1))
        bench $f $BIN/bench-$s-$k n=$(((1<<22)-1))
      done
    done ;;
  cache)
    # Cache misses per operation. With hardware counters (perf_event) the
    # benchmark reports them directly; otherwise cachegrind simulates a
    # 48 KiB 12-way L1D and a 32 MiB 16-way last level cache.
    f=$OUT/cache.csv
    [ -s $f ] || echo "$($BIN/bench-ind-fraction header),cg_ir,cg_d1,cg_ll" > $f
    n=$(((1<<22)-1)); q=$((1<<20))
    for s in $ALL; do
      for ph in insert find+ churn; do
        if $BIN/bench-$s-fraction n=1024 | head -1 | grep -q ",-1.000,-1.000,"; then
          valgrind --tool=cachegrind --cache-sim=yes --instr-at-start=no \
            --D1=49152,12,64 --LL=33554432,16,64 \
            --cachegrind-out-file=$OUT/cg.out \
            $BIN/bench-$s-fraction n=$n q=$q cg=$ph seed=1 > $OUT/cg.csv 2> /dev/null
          row=$(grep ",$ph," $OUT/cg.csv)
          tot=$(cgtotals $OUT/cg.out)
          echo "$row,$tot" >> $f
        else
          REPS=1 bench $f $BIN/bench-$s-fraction n=$n q=$q
        fi
      done
    done
    rm -f $OUT/cg.out $OUT/cg.csv ;;
  *) echo "Unknown experiment $e" >&2 ;;
  esac
done
