#!/bin/bash
# Randomized differential tests of every structure, key type and a range
# of parameters. Usage: ./run_tests.sh [bindir] (default bin64)
# With VALGRIND=1 every test runs under valgrind memcheck (fewer seeds).
BIN=${1:-bin64}
SEEDS=${SEEDS:-"1 2 3"}
if [ -n "$VALGRIND" ]; then
  VG="valgrind -q --error-exitcode=99 --leak-check=full --errors-for-leak-kinds=definite,indirect"
  SEEDS=${VG_SEEDS:-"1"}
  SIZES="40 300"
  OPS=3000
else
  VG=""
  SIZES="40 300 2000"
  OPS=10000
fi

runs=0
fails=0
run() { # program arguments...
  runs=$((runs+1))
  if ! out=$($VG "$@" 2>&1); then
    fails=$((fails+1))
    echo "FAILED: $*"
    echo "$out" | tail -5
  fi
}

for k in fraction u32 u64; do
  for s in $SEEDS; do
    for U in $SIZES; do
      a="seed=$s U=$U ops=$OPS"
      for r in 0.5 0.25 0.1 0.01 0.9; do
        run $BIN/difftest-clrs-$k $a r=$r
      done
      for c in 0.5 1 2 3; do
        for r in 0.5 0.1 0.02; do
          run $BIN/difftest-hyb-$k $a r=$r c=$c
        done
      done
      for ta in "4 0.25" "5 0.3" "8 0.1" "8 0.25" "41 0.137" "100 0.3" "10 0.4" "3 0.1"; do
        set -- $ta
        run $BIN/difftest-ind-$k $a t=$1 alpha=$2
      done
      for x in splay rb sorted stdset tlx; do
        [ -x $BIN/difftest-$x-$k ] && run $BIN/difftest-$x-$k $a
      done
    done
  done
done

echo "$runs tests, $fails failed"
[ 0 -eq $fails ]
