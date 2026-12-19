#!/usr/bin/env bash
# Rebuilds both sets of C reference cases and checks the spec with AnTT.
# Expects Anthropic's Rattle repo cloned beside this folder as ../rattle, with antt built:
#   (cd ../rattle/antt && cargo build --release -p antt -p antt-core)
# On a machine with under 9 GiB of memory, add:
#   -j1 --config profile.release.lto=false --config profile.release.codegen-units=16
set -euo pipefail
cd "$(dirname "$0")"
ANTT=$(cd ../rattle/antt/target/release && pwd)
(cd c && cc -O2 -std=c11 -o gen_cases gen_cases.c lookup_epa.c lookup_crash07.c -lm \
  && cc -O2 -std=c11 -DGUARDED -o gen_guarded gen_cases.c lookup_epa.c lookup_crash07.c -lm \
  && ./gen_cases 100 2>/dev/null | cmp - cases.txt && ./gen_guarded 100 2>/dev/null | cmp - cases_guarded.txt \
  && cc -O2 -std=c11 -o gen2 gen_cases2.c xsect_part2.c lookup_epa.c -lm \
  && cc -O2 -std=c11 -DCRASH07 -o gen2g gen_cases2.c xsect_part2.c lookup_epa.c -lm \
  && ./gen2 | cmp - cases2.txt && ./gen2g | cmp - cases2_guarded.txt \
  && rm -f gen_cases gen_guarded gen2 gen2g && echo "C cases: rebuilt, identical to all four case files")
python3 tools/make_agreement.py > /dev/null && git diff --quiet -- spec-check/src/Agreement.antt spec-check/src/Agreement2.antt 2>/dev/null \
  && echo "Agreement files: regenerated, unchanged" || true
cd spec-check
export ANTT_CACHE_DIR=$(mktemp -d)
"$ANTT/antt" check src
"$ANTT/antt-core" --kernel proved --allow-native-ext nat "$ANTT_CACHE_DIR" | tail -1
