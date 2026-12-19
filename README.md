# swmm5-xsect-rattle

EPA SWMM 5.2.4's circular cross-section lookup, ported to [Rattle](https://github.com/anthropics/rattle) (Anthropic's verified Rust-like language, research preview released 17 December 2026), with a spec in AnTT that is checked against EPA's compiled C bit for bit.

This is step 1 of putting SWMM5 under Rattle: the table `lookup()` in `src/solver/xsect.c` that every circular and force-main conduit uses for area, depth and hydraulic radius.

## What is checked, and what is not yet

| Piece | Status |
|---|---|
| `rattle/specs/Lib.antt`, the spec of EPA's `lookup()` and `xsect_getAofY` (circular), in IEEE 754 binary64, operation for operation | **Checked by AnTT** |
| The spec gives the same 64 bits as EPA's compiled C at 284 inputs on each of A_Circ, Y_Circ and R_Circ (852 cases) | **Checked by AnTT**, by computation (`refl`), and rechecked by AnTT's slow verified kernel |
| `lookup_guarded`, EPA's lookup with the CRASH-07 guard, gives the same bits as the patched C at 299 inputs per table (897 cases), including NaN, ±inf, negatives, -0.0, 10¹² and 5×10²⁷ | **Checked by AnTT**, same way |
| The three circular tables meet the port's table bound; the port's domain lies inside the range where EPA's `(int)` cast is defined | **Checked by AnTT** |
| x = -1, -0.0, NaN, +inf and 10¹² lie outside the domain, and at x = -1 EPA's index is -50 | **Checked by AnTT** |
| `rattle/src/lib.rt`: the Rattle port with `requires`/`ensures` contracts | **Written, not yet compiled.** The Rattle compiler needs a 4 to 6 hour bootstrap on 12 cores and 32 GiB; this session had 2 cores and 7 GiB |
| `rattle/proofs/`: the program-level proofs (no NaN, the cast fits, the code computes the spec) | **Not done.** Only the default tactic is set; the float goals are listed in `proofs/Lib.antt` |

So the spec is pinned to EPA's real behaviour. The port has not yet been proved to meet that spec.

## The fault: EPA's `lookup()` has no guard on its index (CRASH-07)

This fault was found first by Caleb Buahin's AI code review of SWMM, [HydroCouple/swmm-code-review](https://github.com/HydroCouple/swmm-code-review), as [CRASH-07](https://github.com/HydroCouple/swmm-code-review/tree/main/5-crashes/CRASH-07-xsection-lookup-nan-index), and reported to EPA through [issue #235](https://github.com/USEPA/Stormwater-Management-Model/issues/235). CRASH-07 has three one-conduit decks that reach it at `swmm_start()`: a circular conduit 1e-30 ft across (a valid number the input checks accept), a `nan` diameter, and a `nan` initial flow. It also finds the same unchecked conversion in `tabular_getdSdA()` and `getYcritEnum()`, and gives the fix. OpenSWMM 6 already guards its own `lookup()`; its `getYcrit()` and `tabular_getdSdA()` still convert unchecked values. This project adds a second route to the same fault: Rattle will not compile the cast without the guard.

`src/solver/xsect.c`, `lookup()` (from line 1474), as it is in 5.2.4:

```c
    delta = 1.0 / ((double)nItems-1);
    i = (int)(x / delta);
    if ( i >= nItems - 1 ) return table[nItems-1];
    ...
    y = table[i] + (x - x0) * (table[i+1] - table[i]) / delta;
```

There is no check that `i >= 0`, and in C `(int)` of a NaN or of a number past `INT_MAX` is undefined. On x86 it gives `INT_MIN`. From `c/crash_demo.c`, calling EPA's own `lookup()` on A_Circ:

| y/yFull | `(int)(x/delta)` | Result |
|---|---|---|
| 0.5 | 25 | 0.5 |
| -1 | -50 | A read 50 slots before the table: a different garbage value from run to run (1.5e-323, 9.9e-324) |
| 10¹² | -2147483648 | Segmentation fault |
| NaN | -2147483648 | Segmentation fault |

`xsect_getAofY` returns 0 for `y <= 0.0`, but a NaN fails that test and reaches `lookup()`. This is the kind of fault Rattle won't compile: in the port the cast is `(x / delta).trunc() as usize`, and Rattle makes the code prove that the value is whole, isn't -0 and fits. The only way to prove that is the `domain` clause, so every caller must now show its depth ratio is a positive finite number no larger than 2^25.

## The guarded version needs no domain clause

CRASH-07's fix adds two lines to `lookup()`:

```c
    if ( !(x > 0.0) ) return table[0];
    if ( x > 1.0 ) return table[nItems-1];
```

`lookup_guarded` in `rattle/src/lib.rt` is those two lines and a call to `lookup`. Its contract asks nothing of `x`: past the guards, 0 < x ≤ 1, which is exactly what `lookup`'s `domain` clause wants. The spec `lookup_guarded` matches the patched C bit for bit on all 897 cases. Writing the first guard the obvious C way, `if ( x < 0.0 )`, which a NaN passes, makes the check fail on all three tables. On the 279 distinct ordinary inputs the guarded and stock C give identical bits, as CRASH-07 says.

## How it was checked

1. `c/lookup_epa.c` is EPA's `lookup()` copied verbatim, and `c/tables.h` holds A_Circ, Y_Circ and R_Circ copied from `xsect.dat`.
2. `c/gen_cases.c` runs it on 284 inputs per table (every segment end k/50 and its two float neighbours, the low-end quadratic, values above 1 up to 2^25, and 100 pseudo-random points; 279 are distinct) and writes the result bits to `c/cases.txt`. Built with `-DGUARDED` it runs `c/lookup_crash07.c` on the same inputs plus 15 hostile ones and writes `c/cases_guarded.txt`. gcc -O0, gcc -O2 and clang -O2 give identical files, with no FMA contraction.
3. `spec-check/` is an AnTT project. `Spec.antt` is a link to the crate's own `rattle/specs/Lib.antt`, so the file checked is the file the contracts use. `Agreement.antt` (written by `tools/make_agreement.py`) proves that both specs match every case, and `Domain.antt` proves the domain facts.
4. Mutation tests, to be sure the check has teeth:
   - One result changed by one ulp: rejected.
   - The spec's `((x-x0)*(t1-t0))/delta` regrouped as `(x-x0)*((t1-t0)/delta)`, which is the same in real arithmetic but rounds differently: rejected on all three tables.
   - The low-end quadratic switched off: rejected.

   The spec is EPA's arithmetic exactly, not a close approximation.

Checking takes about 2 seconds. AnTT's slow kernel, which Anthropic verified via Aeneas, rechecks all 5,540 items in about half a second. Both trust AnTT's native big-number extension (`nat`) for 896 answers.

## Reproduce

```sh
git clone https://github.com/anthropics/rattle
git clone https://github.com/SWMMBobSWMM6/swmm5-xsect-rattle   # beside it
(cd rattle/antt && cargo build --release -p antt -p antt-core)
#   under 9 GiB of memory, add: -j1 --config profile.release.lto=false --config profile.release.codegen-units=16
#   the pinned nightly wasn't reachable here; stable Rust 1.97 built antt without changes
./swmm5-xsect-rattle/check.sh
```

## Finishing step 1 (needs the Rattle compiler)

On a machine with 12 cores and 32 GiB: `cd rattle/rattle && ./bootstrap.sh`, put this crate in a Bazel module that names `@rattle` (see `rattle/tests/outside`), then `bazel run //rattle:swmm_xsect.dev`. Expected open goals: the cast, the NaN goal for each float operation, and `value`. Follow the pattern of `rattle/tests/programs/quadratic/roots/proofs/NoNan.antt`. After that come monotonicity over floats (the float version of the SwmmXsect Lean theorems) and the area↔depth round trip.

## Layout

```
c/            EPA's lookup() verbatim, the CRASH-07 patched copy, the tables, the case generator,
              cases.txt, cases_guarded.txt, crash_demo.c
tools/        make_agreement.py: writes spec-check/src/Agreement.antt from the case files
rattle/       the Rattle crate: src/lib.rt, specs/Lib.antt, proofs/Lib.antt, BUILD.bazel
spec-check/   AnTT project: Spec (link to rattle/specs/Lib.antt), Agreement, Domain
check.sh      rebuilds the cases and runs both AnTT checks
```

## Credits and AI use

This project is under the MIT License (see `LICENSE`). The fault and its fix are CRASH-07 of Caleb Buahin's [HydroCouple/swmm-code-review](https://github.com/HydroCouple/swmm-code-review); the two guard lines in `c/lookup_crash07.c` come from its `CRASH-07_swmm530.patch` (© 2026 HydroCouple Developers, Apache-2.0). EPA SWMM 5.2.4 source, copied in `c/lookup_epa.c` and `c/tables.h`, is public domain (US EPA). Rattle and AnTT are © 2026 Anthropic PBC, Apache-2.0; this project builds against them and copies none of their code.

AI use: Claude (Anthropic, Opus 5.5) did most of this work at Robert Dickinson's direction. It read the Rattle and AnTT documentation, wrote the Rattle port, the AnTT spec and theorems, and the C harness, built AnTT, ran the checks and mutation tests, and wrote this README. An earlier version of this README misstated the case count (852 per table instead of 284) and presented the fault as new; both were corrected once the AI checked the counts and found CRASH-07. Robert Dickinson chose the target (step 1, the circular cross-section kernel) and the direction. Every "checked" claim above comes from a run of the tools, not from the AI's judgement. Bob is responsible for what is published.
