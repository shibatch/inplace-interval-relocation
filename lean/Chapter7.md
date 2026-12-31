# In-place interval relocation, review 37, Sections 5–7

Run with Lean 4.19.0 and Std, no Mathlib.

    lake build
    lake env lean Audit.lean

See Chapter5.md and Chapter6.md for the earlier proofs. The new namespace
is Cycle.Seven. Audit.lean prints signatures and dependencies.

## Theorem 6 — Program equivalence and size

Image7.lean, theorem6 combines the relocation property with bounds for
every stage of a Generated derivation. Generated binds an input trace,
the indexed templates and the unit invocations of a staged program.
It permits legal slice partitions and valid Section 6 stopping points.
It does not take equality of output memories as a hypothesis.

* Blocks.lean lowers each row once. memo proves that following table
  references denotes the earlier full reverse compiler. cut_correct
  constructs both sides at any valid pivot rank, identifies its edge
  and proves both reverse blocks against back. In a repetition only the
  intersecting child is visited, with signed offsets and loop references
  for the rest. The two blocks use at most eight records per level.
* Private7.lean proves the indexed private cycle cut unfolds to split,
  including the virtual-pivot case. Image7.fill and fill_ok describe
  a topological pass for edge counts and purity. The part of meta past
  the array end is a proof extension. The child indices decrease.
* Lowering.lean connects the first and last cuts to Snapshot and Reuse.
  Groups.lean covers private cycles and external all-real slices.
  Chapter7.lean proves emitted groups can precede active paths and
  compares arbitrary managed results to Section 6. Scratch contents
  and private temporaries are not observable results.
* Fusion.lean and Widen7.lean prove the local translation rewrite in
  either safe direction, including overlap, exact range union, and
  equality of the RAM state with a compiled unit chain. in_context
  permits arbitrary surrounding code with live scratch. specialize_width
  verifies the common-width criterion for a list of invocations.
* Size7.lean and Lanes7.lean count an indexed table, a template per
  descriptor including all three possible cuts, and two driver records
  per descriptor at most. For P path rows, r descriptors, height bound
  h and wave list length w, with_drivers proves

      storage    ≤ P + r(6 + 24h) + w
      generation ≤ 3P + r(7 + 27h) + w

  Generation counts two per-row passes, cut node visits and emitted
  records under unit-cost word arithmetic and indexed access. It does
  not measure Lean runtime. A reference occupies one slot. Full slices
  use a counted loop, followed by an optional tail. The expanded lists
  of jobs, lane offsets and proof-level linked Code are denotations, not
  the stored representation. The bound is independent of repeat counts.
* SevenTests.lean supplies a concrete Generated derivation with two
  stages, proves equality to the Section 6 example for arbitrary RAM,
  and checks signed repetition cuts and exact and partial slice cases.

## Scope

The proofs concern indexed paths and abstract execution over transfer
units. The input to the compiler proof includes a valid stage trace and
the correspondence between descriptor invocations and path lanes.
The size model counts a compact descriptor driver, not storage for an
arbitrary explicit lane schedule. The local fusion proof is separate
from choosing candidates. No proof is claimed for a particular heuristic,
a full mixed-width propagation implementation, a C++ or Vulkan binary,
or physical memory limits. The [extension for Sections 7.4 and 7.5](Chapter7Extended.md) covers
loop blocking and dynamic call counting under their own hypotheses.
