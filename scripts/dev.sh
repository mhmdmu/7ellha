#!/usr/bin/env bash
# Quick commands for building, running and testing 7ellha (Linux/macOS/Git Bash).
#   scripts/dev.sh build [--console]
#   scripts/dev.sh run   [--console] [-- app args]
#   scripts/dev.sh test  [--console] [--case <name>]
#   scripts/dev.sh format | check-format | clean
# --console builds the plain console UI in build-console/ instead of FTXUI in build/.
set -euo pipefail
cd "$(dirname "$0")/.."

cmd="${1:-help}"
shift || true
ui=ON
dir=build
case_name=""
args=()
while [[ $# -gt 0 ]]; do
  case "$1" in
    --console) ui=OFF; dir=build-console ;;
    --case) case_name="${2:?--case needs a test name}"; shift ;;
    --) shift; args=("$@"); break ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done

build() {
  cmake -S . -B "$dir" -DHELLHA_USE_FTXUI="$ui"
  cmake --build "$dir" --config Release --parallel
}

source_files() {
  find src tests examples include \( -name '*.cpp' -o -name '*.hpp' \) | sort
}

need_clang_format() {
  command -v clang-format >/dev/null || { echo "clang-format not found. Install: pip install clang-format==18.1.8" >&2; exit 1; }
  case "$(clang-format --version)" in
    *"version 18."*) ;;
    *) echo "warning: CI uses clang-format 18.1.8, you have: $(clang-format --version)" >&2 ;;
  esac
}

case "$cmd" in
  build) build ;;
  run) build; "$dir/hellha" ${args[@]+"${args[@]}"} ;;
  test)
    build
    if [[ -n "$case_name" ]]; then "$dir/hellha_service_tests" --case "$case_name"
    else ctest --test-dir "$dir" -C Release --output-on-failure; fi ;;
  format) need_clang_format; source_files | xargs clang-format -i ;;
  check-format) need_clang_format; source_files | xargs clang-format --dry-run --Werror ;;
  clean) rm -rf build build-console ;;
  *) sed -n '2,7p' "$0" | sed 's/^# \{0,1\}//' ;;
esac
