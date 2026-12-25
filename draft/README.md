# Drafts, not proved

`lib.rt` is the whole port, ten functions. Six of them are proved, and those are what the crate in `../rattle` holds. The other four are the critical-depth chain: `qcrit`, `ycrit_enum`, `circ_ycrit` and `circ_ycrit_guarded`. They are not part of any build here.

On 25 December 2026 the compiler accepted all ten functions and their contracts in a trial run (`swmm_xsect.dev`, which gives no verdict). That was before `lookup` gained its `size` promise; this file has not been run as it now stands. The four had 51 open goals between them. `Invariants.antt` drafts the two loop invariants of `ycrit_enum` as comments.

Their contracts are probably too loose. They allow an infinite flow and a vanishingly small width, and then `(q - q0) / (qc - q0)` in `ycrit_enum` looks able to come to infinity minus infinity, a NaN. That comes from reading the code and has not been tested. Asking for a finite flow and a minimum width should close it.
