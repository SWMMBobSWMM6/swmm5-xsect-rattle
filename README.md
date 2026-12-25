# swmm5-xsect-rattle

EPA SWMM 5.2.4's circular cross-section lookup, the egg-shape slope routine and circular critical depth, ported to [Rattle](https://github.com/anthropics/rattle) (Anthropic's verified Rust-like language, research preview released 17 December 2026), with a spec in AnTT that is checked against EPA's compiled C bit for bit.

This is step 1 of putting SWMM5 under Rattle: the table `lookup()` in `src/solver/xsect.c` that every circular and force-main conduit uses for area, depth and hydraulic radius, and the two other places in `xsect.c` with the same unguarded table-index cast, `tabular_getdSdA()` and the critical-depth enumeration `getYcritEnum()`.

## What is checked, and what is not yet

| Piece | Status |
|---|---|
| `rattle/specs/Lib.antt`, the spec of EPA's `lookup()` and `xsect_getAofY` (circular), in IEEE 754 binary64, operation for operation | **Checked by AnTT** |
| The spec gives the same 64 bits as EPA's compiled C at 284 inputs on each of A_Circ, Y_Circ and R_Circ (852 cases) | **Checked by AnTT**, by computation (`refl`), and rechecked by AnTT's slow verified kernel |
| `lookup_guarded`, EPA's lookup with the CRASH-07 guard, gives the same bits as the patched C at 299 inputs per table (897 cases), including NaN, ±inf, negatives, -0.0, 10¹² and 5×10²⁷ | **Checked by AnTT**, same way |
| The three circular tables meet the port's table bound; the port's domain lies inside the range where EPA's `(int)` cast is defined | **Checked by AnTT** |
| x = -1, -0.0, NaN, +inf and 10¹² lie outside the domain, and at x = -1 EPA's index is -50 | **Checked by AnTT** |
| `tabular_getdSdA()` on S_Egg: the spec gives EPA's bits on 126 cases (six egg sizes, 0.5 to 10 ft), and the guarded spec gives the CRASH-07 patched bits on 168 (adding NaN, ±inf, negatives, -0.0, 10³⁰⁰) | **Checked by AnTT** |
| Critical depth of a circular conduit (`xsect_getYcrit` → `getYcritEnum` → `getQcritical`, with `sqrt` and the A_Circ and W_Circ lookups): EPA's bits on 156 cases (six diameters, flows from 10⁻¹² to 10 times the full-pipe critical flow, zero, negative, +inf), and the guarded version's on 168 (adding NaN flows). The first estimate `1.01·(q²/g/yFull)^¼` is an input, because C's `pow()` is not correctly rounded | **Checked by AnTT** |
| EPA's critical-depth cap lets a NaN estimate through to the cast; CRASH-07's cap does not | **Checked by AnTT** |
| `rattle/`: six functions ported to Rattle: `lookup`, `lookup_guarded`, `circ_area_of_depth`, `circ_width`, `tabular_dsda` and `tabular_dsda_guarded`. No float step makes a NaN, the `usize` casts are defined, every table index is in bounds, and each result equals its spec | **Proved by Rattle**, in a full build of the crate |
| `draft/`: the critical-depth chain, four functions | **Not proved.** They compile with their contracts in a trial run, which gives no verdict, and have 51 open goals. Their contracts are probably too loose: see `draft/README.md` |

So the spec is pinned to EPA's real behaviour on the test cases, and the port of these six functions is proved to compute that spec.

What this does not show:

- The proof is about the Rattle port, not EPA's C. The link between the spec and the C is the test cases, not a proof.
- Each function is proved for the inputs its contract allows:
  - `lookup`: a positive `x` up to 2^25 (+0 included). `lookup_guarded`: every double.
  - `circ_area_of_depth`: a depth that is a number and, when positive, has y / yFull in `lookup`'s range; yFull > 0; aFull no larger than 2^500 in size.
  - `circ_width`: y / yFull in `lookup`'s range, 0 < yFull ≤ 2^25 and 0 < wMax ≤ 2^60.
  - `tabular_dsda`: a / aFull in `lookup`'s range, 0 < aFull ≤ 2^25 and sFull no larger than 2^500 in size. `tabular_dsda_guarded`: the same shape, and every double for `a`.
- The functions that take a table need its entries to be numbers no larger than 2 in size, which the circular tables and S_Egg are.
- "Not a NaN" is not always "finite": a slope over a tiny enough aFull can still be infinite.
- Rattle is a research preview. The compiler was built from source here, and its own bootstrap says that no theorem covers that binary.

## How the proof works

`rattle/proofs/Small.antt` has one idea: `Small k x` says that the double `x` is finite and no larger than 2^k in size. Sums, differences, products and quotients keep such a bound, so a chain of them never overflows and never makes a NaN.

| File | What it proves |
|---|---|
| `Small.antt` | the bound, and how each operation keeps it |
| `Pieces.antt` | the bounds on what goes in: the depth ratio, the table entries, `delta` and the constants |
| `Steps.antt` | the bound after each step of `lookup`, in the code's own order |
| `Index.antt` | `(x / delta).trunc() as usize` is defined, and gives the spec's index. This is the cast that CRASH-07 is about |
| `Value.antt` | the branches of the code give the spec's value |
| `Slope.antt` | both slope routines: the bounds, the clamp on the last segment, and that the guards leave `a / aFull` in range |
| `Lib.antt` | the answers to Rattle's goals, from the files above |

`lookup` also promises that its result is finite (`size`, at most 2^68). The area needs that, since infinity times a zero aFull would be a NaN.

Four mutation tests on the trial run, each rejected:

- `if !(x > 0.0)` in `lookup_guarded` changed to `if x <= 0.0`, which a NaN passes: the call to `lookup` no longer meets its `domain` clause, and that is the one goal left open.
- The `domain` clause taken off `lookup`, which leaves it as EPA wrote it: the proofs that use the clause no longer check, and `x / delta` can no longer be shown not to be a NaN.
- `if !(alpha > 0.0)` in `tabular_dsda_guarded` changed to `if alpha <= 0.0`, which a NaN passes: `a / a_full` can no longer be shown not to be a NaN.
- The clamp `i = 51 - 2` in `tabular_dsda` changed to `i = 51 - 1`: `table[i + 1]` is no longer in bounds.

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

## The other two casts: slope and critical depth

CRASH-07 finds the same cast in two more places in 5.2.4's `xsect.c`.

`tabular_getdSdA()`, line 1441, used by egg, horseshoe, gothic and the other table shapes:

```c
    i = (int)(alpha / delta);
    if ( i >= nItems - 1 ) i = nItems - 2;
```

`getYcritEnum()`, line 1651, reached from `xsect_getYcrit()` for circular and most closed shapes:

```c
        y = 1.01 * pow(q2g / xsect->yFull, 1./4.);
        if (y >= xsect->yFull) y = 0.97 * xsect->yFull;   // a NaN passes
    ...
    i1 = (int)(y0 / dy);
```

`c/xsect_part2.c` copies both routines and their callees verbatim from 5.2.4 (the area and width lookups cut to the circular case, and the `pow()` estimate passed in), stock and with `-DCRASH07`. The spec and the draft port follow them line by line, including both search loops of `getYcritEnum()`; the spec writes each loop as a function of how many passes are left.

One result needs saying plainly. Swapping CRASH-07's NaN-safe cap for EPA's cap in the guarded critical-depth spec still matches every case, because in the spec a NaN estimate gives the same answer, depth 0, either way: AnTT's `to_signed` is a total function, while in C the cast is undefined behaviour. So for this routine bit agreement cannot show why the guard matters. What does is the Rattle cast obligation, and `Domain.antt` proves the two facts it rests on: EPA's cap returns a NaN for a NaN estimate, and CRASH-07's returns 0.97·yFull.

## How it was checked

1. `c/lookup_epa.c` is EPA's `lookup()` copied verbatim, and `c/tables.h` holds A_Circ, Y_Circ and R_Circ copied from `xsect.dat`.
2. `c/gen_cases.c` runs it on 284 inputs per table (every segment end k/50 and its two float neighbours, the low-end quadratic, values above 1 up to 2^25, and 100 pseudo-random points; 279 are distinct) and writes the result bits to `c/cases.txt`. Built with `-DGUARDED` it runs `c/lookup_crash07.c` on the same inputs plus 15 hostile ones and writes `c/cases_guarded.txt`. gcc -O0, gcc -O2 and clang -O2 give identical files, with no FMA contraction.
3. `spec-check/` is an AnTT project. `Spec.antt` is a link to the crate's own `rattle/specs/Lib.antt`, so the file checked is the file the contracts use. `Agreement.antt` (written by `tools/make_agreement.py`) proves that both specs match every case, and `Domain.antt` proves the domain facts.
4. Mutation tests, to be sure the check has teeth:
   - One result changed by one ulp: rejected.
   - The spec's `((x-x0)*(t1-t0))/delta` regrouped as `(x-x0)*((t1-t0)/delta)`, which is the same in real arithmetic but rounds differently: rejected on all three tables.
   - The low-end quadratic switched off: rejected.

   The spec is EPA's arithmetic exactly, not a close approximation.

Checking takes about 5 seconds: 82 declarations, none rejected. AnTT's slow kernel, which Anthropic verified via Aeneas, then rechecks everything and passes. Both trust AnTT's native big-number extension (`nat`).

## Reproduce

```sh
git clone https://github.com/anthropics/rattle
git clone https://github.com/SWMMBobSWMM6/swmm5-xsect-rattle   # beside it
(cd rattle/antt && cargo build --release -p antt -p antt-core)
#   under 9 GiB of memory, add: -j1 --config profile.release.lto=false --config profile.release.codegen-units=16
#   the pinned nightly wasn't reachable here; stable Rust 1.97 built antt without changes
./swmm5-xsect-rattle/check.sh
```

## Building Rattle on Windows (WSL2)

A Windows PC with enough memory can run the bootstrap in WSL2. WSL2 gives Linux half the PC's memory unless told otherwise, so first create `%UserProfile%\.wslconfig`, for example on a 32 GB PC. Keep `processors` at 12 even if the PC has more: the later build stages start one job per processor, and Rattle sizes the build at 12 cores with 32 GiB:

```ini
[wsl2]
memory=28GB
processors=12
swap=32GB
```

Then, in PowerShell, `wsl --install -d Ubuntu` if Ubuntu isn't installed, or `wsl --shutdown` if it is, so the settings take effect. In Ubuntu:

```sh
mkdir -p ~/rattle-work && git clone https://github.com/SWMMBobSWMM6/swmm5-xsect-rattle ~/rattle-work/swmm5-xsect-rattle
bash ~/rattle-work/swmm5-xsect-rattle/tools/build_rattle_wsl.sh
```

`tools/build_rattle_wsl.sh` installs the packages, rustup and bazelisk, clones Rattle beside this repo, and runs `./bootstrap.sh`, logging to `~/rattle-work/bootstrap.log`.

On 24 December 2026 this took 2 hours 21 minutes on an i9-13900HX laptop with 32 GB, using these settings, and ended with "Stages 4 and 5 are equal."

## Building the proved crate

With the compiler built, make a small Bazel module beside the two clones and build the crate in it:

```sh
cd ~/rattle-work && mkdir -p swmm-check && cd swmm-check
cp ../rattle/rattle/tests/outside/.bazelversion .
cat > MODULE.bazel <<'EOM'
bazel_dep(name = "rattle")
local_path_override(module_name = "rattle", path = "../rattle/rattle")
EOM
touch BUILD.bazel && cp -r ../swmm5-xsect-rattle/rattle rattle
bazel run //rattle:swmm_xsect.dev    # the trial: seconds, lists open goals, no verdict
bazel build //rattle:swmm_xsect      # the verdict: checks every proof
```

The first build also checks Rattle's own library, and took under 3 minutes on that laptop.

## What is next

The critical-depth chain in `draft/`: tighter contracts first, then invariants for the two search loops of `getYcritEnum()`. After that come monotonicity over floats (the float version of the SwmmXsect Lean theorems) and the area↔depth round trip.

## Layout

```
c/            EPA's lookup() verbatim, the CRASH-07 patched copy, tabular_getdSdA() and the critical-
              depth routines (xsect_part2.c), the tables, the two case generators, the four case
              files, crash_demo.c
tools/        make_agreement.py: writes spec-check/src/Agreement.antt and Agreement2.antt from the case files;
              build_rattle_wsl.sh: builds the Rattle compiler in WSL2
rattle/       the proved Rattle crate: src/lib.rt, specs/Lib.antt, proofs/, BUILD.bazel
draft/        the whole port, with the four functions that are not proved yet
spec-check/   AnTT project: Spec (link to rattle/specs/Lib.antt), Agreement, Agreement2, Domain
check.sh      rebuilds the cases and runs both AnTT checks
```

## Credits and AI use

This project is under the MIT License (see `LICENSE`). The fault and its fix are CRASH-07 of Caleb Buahin's [HydroCouple/swmm-code-review](https://github.com/HydroCouple/swmm-code-review); the two guard lines in `c/lookup_crash07.c` come from its `CRASH-07_swmm530.patch` (© 2026 HydroCouple Developers, Apache-2.0). EPA SWMM 5.2.4 source, copied in `c/lookup_epa.c` and `c/tables.h`, is public domain (US EPA). Rattle and AnTT are © 2026 Anthropic PBC, Apache-2.0; this project builds against them and copies none of their code.

AI use: Claude (Anthropic, Opus 5.5 and, for the Rattle proofs, Opus 5.6) did most of this work at Robert Dickinson's direction. It read the Rattle and AnTT documentation, wrote the Rattle port and its proofs, the AnTT spec and theorems, and the C harness, built AnTT, ran the checks and mutation tests, and wrote this README. An earlier version of this README misstated the case count (852 per table instead of 284) and presented the fault as new; both were corrected once the AI checked the counts and found CRASH-07. Robert Dickinson chose the target (step 1, the circular cross-section kernel) and the direction, and built the Rattle compiler and ran the proofs on his own PC. Every "checked" claim above comes from a run of the tools, not from the AI's judgement. Bob is responsible for what is published.
