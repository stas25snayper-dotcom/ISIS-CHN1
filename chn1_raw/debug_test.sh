#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
out="${1:-$ROOT/chain_out/debugger}"
command -v gdb >/dev/null || { echo "Install GDB first"; exit 2; }
cmake -S "$HERE" -B "$ROOT/build-debug" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$ROOT/build-debug" --parallel
mkdir -p "$out"
out="$(cd "$out" && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
bin="$ROOT/build-debug/chain_poc"
# Backtrace from an intentional signal; debugger saves a temporary core.
(
    cd "$tmp"
    gdb -nx -q -batch -ex 'set pagination off' -ex 'set confirm off' -ex 'run --crash-test' -ex bt -ex 'generate-core-file core' "$bin" >"$out/crash.txt" 2>&1
    test -s core
    gdb -nx -q -batch -ex bt "$bin" core >"$out/backtrace.txt" 2>&1
)
grep -q SIGSEGV "$out/crash.txt"
grep -q main "$out/backtrace.txt"
echo "Debugger and core dump analysis: PASS"
