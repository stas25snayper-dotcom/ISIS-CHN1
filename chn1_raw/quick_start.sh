#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
case "${1:-}" in
  build)
    if command -v cmake >/dev/null 2>&1; then
      cmake -S "$HERE" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Release
      cmake --build "$ROOT/build" --parallel
      ctest --test-dir "$ROOT/build" --output-on-failure
    else
      # Equivalent fallback for environments with a C++ compiler but no CMake.
      mkdir -p "$ROOT/build"
      cd "$HERE"
      "${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic chain_main.cpp raw_socket.cpp chain_runner.cpp timing_stats.cpp chain_message.cpp chain_work.cpp config.cpp l2.cpp -o "$ROOT/build/chain_poc"
      "${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wpedantic test_core.cpp chain_message.cpp chain_work.cpp config.cpp l2.cpp -o "$ROOT/build/test_core"
      "$ROOT/build/test_core"
      python3 "$HERE/integration_test.py" "$ROOT/build/chain_poc"
    fi
    ;;
  local)
    seconds="${2:-60}"
    [[ "$seconds" =~ ^[1-9][0-9]{0,4}$ ]] && ((seconds<=3600)) || { echo "Duration must be 1..3600 seconds"; exit 2; }
    out="${3:-$ROOT/chain_out/local_${seconds}s_$(date +%Y%m%d_%H%M%S)}"
    port="${BASE_PORT:-38100}"
    bin="${CHAIN_BIN:-$ROOT/build/chain_poc}"
    [[ -x "$bin" ]] || { echo "Run the build command first"; exit 2; }
    mkdir -p "$out"
    [[ -z "$(ls -A "$out")" ]] || { echo "Output directory is not empty: $out"; exit 2; }
    p2="" p3=""
    cleanup() {
      for p in "$p2" "$p3"; do
        if [[ -n "$p" ]]; then kill "$p" 2>/dev/null || true; wait "$p" 2>/dev/null || true; fi
      done
    }
    trap cleanup EXIT
    trap 'exit 130' INT
    trap 'exit 143' TERM
    "$bin" --role 2 --seconds "$((seconds+10))" --base-port "$port" --config "$HERE/chain.conf.example" >"$out/node2.log" 2>&1 & p2=$!
    "$bin" --role 3 --seconds "$((seconds+10))" --base-port "$port" --config "$HERE/chain.conf.example" >"$out/node3.log" 2>&1 & p3=$!
    for _ in {1..100}; do
      if grep -q READY "$out/node2.log" && grep -q READY "$out/node3.log"; then break; fi
      kill -0 "$p2" 2>/dev/null && kill -0 "$p3" 2>/dev/null || break
      sleep .05
    done
    grep -q READY "$out/node2.log" && grep -q READY "$out/node3.log" || { echo "Workers failed to start"; cat "$out/node2.log" "$out/node3.log"; exit 1; }
    rc=0
    "$bin" --role 1 --seconds "$seconds" --base-port "$port" --config "$HERE/chain.conf.example" --out "$out" >"$out/node1.log" 2>&1 || rc=$?
    echo "$rc" >"$out/exit_code.txt"
    cat "$out/node1.log"
    if [[ -f "$out/chain_summary.txt" ]]; then
      python3 "$HERE/check_results.py" "$out" --plot
    else
      echo "No run summary produced."
      exit 1
    fi
    echo "Results: $out"
    exit "$rc"
    ;;
  *) echo "Usage: $0 build | local [seconds] [directory]"; exit 2;;
esac
