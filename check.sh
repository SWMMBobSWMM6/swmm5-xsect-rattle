#!/usr/bin/env bash
# Rebuilds the EPA reference cases and checks the spec with AnTT.
# Expects Anthropic's Rattle repo cloned beside this folder as ../rattle, with antt built:
#   (cd ../rattle/antt && cargo build --release -p antt -p antt-core)
# On a machine with under 9 GiB of memory, add:
#   -j1 --config profile.release.lto=false --config profile.release.codegen-units=16
set -euo pipefail
cd "$(dirname "$0")"
ANTT=$(cd ../rattle/antt/target/release && pwd)
(cd c && cc -O2 -std=c11 -o gen_cases gen_cases.c lookup_epa.c -lm && ./gen_cases 100 > cases.new 2>/dev/null \
  && cmp cases.new cases.txt && rm cases.new && echo "EPA cases: rebuilt, identical to cases.txt")
(cd c && cc -O2 -o crash_demo crash_demo.c lookup_epa.c -lm)
cd spec-check
export ANTT_CACHE_DIR=$(mktemp -d)
"$ANTT/antt" check src
"$ANTT/antt-core" --kernel proved --allow-native-ext nat "$ANTT_CACHE_DIR" | tail -1
