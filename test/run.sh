#!/usr/bin/env bash
# test/*_test.cpp を組んで動かし、test/*_test.py (tools/ の Python の道具のテスト) も動かす。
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
# tools/ の Python の道具のテスト (python3 があるときだけ)
if command -v python3 >/dev/null 2>&1; then
 for py in "$ROOT"/test/*_test.py; do
  [[ -e "$py" ]] || continue
  echo "==> $(basename "$py" .py) (python3)"
  if ! python3 "$py"; then
   status=1
  fi
 done
else
 echo "==> python3 が無いので、test/*_test.py を飛ばします"
fi
exit "$status"
