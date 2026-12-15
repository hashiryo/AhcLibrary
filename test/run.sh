#!/usr/bin/env bash
# test/*_test.cpp を組んで動かす。
#   ./test/run.sh               # CXX (既定は c++) で組む
#   CXX=g++ ./test/run.sh
#   SANITIZE=1 ./test/run.sh    # AddressSanitizer と UndefinedBehaviorSanitizer を付ける
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CXX="${CXX:-c++}"
FLAGS=(-std=c++20 -O2 -Wall -Wextra -DLOCAL -I "$ROOT")
if [[ -n "${SANITIZE:-}" ]]; then
 FLAGS+=(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all)
fi
# x86 では AtCoder のジャッジと同じく AVX2 などを使えるようにする
case "$(uname -m)" in
 x86_64 | amd64) FLAGS+=(-mavx2 -mfma -mbmi -mbmi2 -mpopcnt -mlzcnt) ;;
esac

OUT="$ROOT/build/test"
mkdir -p "$OUT"
status=0
for src in "$ROOT"/test/*_test.cpp; do
 name="$(basename "$src" .cpp)"
 echo "==> $name ($CXX${SANITIZE:+, sanitize})"
 "$CXX" "${FLAGS[@]}" -o "$OUT/$name" "$src"
 if ! ASAN_OPTIONS=detect_leaks=0 "$OUT/$name"; then
  status=1
 fi
done
exit "$status"
