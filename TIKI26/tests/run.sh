#!/usr/bin/env bash
# v73a : lance TOUS les tests PC du firmware TIKI26 (stub Arduino no-op).
# Usage : tests/run.sh   (depuis n'importe ou ; sort 1 si au moins un echec)
set -u
cd "$(dirname "$0")/.."

STUBS="tests/stubs"
SRC="TIKI26.ino interface.cpp memoire.cpp capteurs.cpp journal.cpp"

pass=0
fail=0
for t in tests/test_*.cpp; do
  name=$(basename "$t" .cpp)
  log=$(mktemp)
  if g++ -std=c++11 -g -I"$STUBS" -I. "$t" \
        -x c++ -include Arduino.h $SRC -o "$log.bin" 2>"$log" \
     && "$log.bin" >"$log.out" 2>&1; then
    echo "PASS $name"
    pass=$((pass+1))
  else
    echo "FAIL $name"
    tail -20 "$log" "$log.out" 2>/dev/null
    fail=$((fail+1))
  fi
  rm -f "$log" "$log.bin" "$log.out"
done

echo "----"
echo "$pass test(s) reussi(s), $fail echec(s)"
[ "$fail" -eq 0 ]
