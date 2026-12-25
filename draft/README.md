# Drafts, not proved

`lib.rt` is the whole port, ten functions. Only `lookup` and `lookup_guarded` are proved, and those are what the crate in `../rattle` holds. The other eight are not part of any build here.

On 25 December 2026 the compiler accepted all ten functions and their contracts in a trial run (`swmm_xsect.dev`, which gives no verdict). With `lookup` and `lookup_guarded` answered, seven of the other eight had 67 open goals between them. `Invariants.antt` drafts the two loop invariants of `ycrit_enum` as comments.
