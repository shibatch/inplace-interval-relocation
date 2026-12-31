# In-place interval relocation • review 37

Lean 4.19.0, Std only. This project extends the earlier Lemma 3 project.
The original four Lean files are unchanged. The proofs concern the mathematical
Cycle algorithm of sections 4 and 5. They do not certify a C++ or Vulkan binary.

## Run

With elan available, run `lake build` in this directory. The version is pinned
in lean-toolchain. The build checks all default targets including Regression
and Progress. For an independent report on the key declarations run
`lake env lean Audit.lean` after building. No Mathlib dependency is needed.

## Main results

| Review 37 | Lean names | Scope |
|---|---|---|
| §5.1 Lemma 1 | Cycle.lemma1_rows, Cycle.first_return | First return on a packed prefix, partition of the original edges, disjoint interiors and emitted cycles |
| §§4.4–4.5 | Cycle.row_contract, Cycle.row_emit, Cycle.entire_pass, Cycle.batched_equals_elementary | Both splice directions and equal-width merge, emission, restoration of the opposite row and exact agreement of affine repetition with literal contraction on each lane |
| Progress | Cycle.shorter_splice, Cycle.shorter_emit, Cycle.progress, Cycle.finishable | Each nonempty step shortens the prefix. A valid nonempty state admits a step and a completed continuation at unit granularity. |
| §4.7 | Cycle.full_ok, Cycle.split_ok, Cycle.lane_effect | Exact reverse execution of full paths and split ranges, including signed offsets, the saved value and virtual cuts |
| §5.2 Theorem 1 | Cycle.main_guarantee, Cycle.theorem1_rows, Cycle.lower | All requested destinations get their original sources, all other addresses retain their values, the exact managed store trace is a permutation of the distinct required destinations, and every payload-independent schedule has at least this many writes. |
| §5.7 Lemma 3 | Cycle.lemma3_arena | Time, stack and store count under the separate cost abstraction. See Lemma3.md. |

## Proof boundary

**Input.** A transfer unit has a physical integer address and a natural-number
payload. Completion req virt requires normalized nonidentity real moves,
virtual moves marked inactive, and a completed map with unique sources and
the same source and destination sets. These are the postconditions used from
normalization and completion. Sorting, merging the raw requests and computing
the paired set differences are not verified here. No assumption is made
about the initial data or the contents of the saved slot.

**Generation.** Trace starts from the completed edges in two row orders
with the same address axis. A Piece represents one lane of an interval.
The specification uses lists of lanes so the invariant can be stated
independently of storage sharing. In a splice, a is the predecessor block
and b the successor block. Their widths agree after taking the tail of
the longer operand. The retained part stays in the surrounding row.
See Rows.lean for the precise two row patterns. Alignment of the interior
join points is derived from the rows. Emission is allowed only on a common
suffix. The Call paths at that step must encode that suffix in order.
This local encoding condition compares edges, not the outcome of replay.

For acceleration, one complete scan restores the opposite label order.
For each loser and each offset, batched_equals_elementary proves equality of
the complete sequence of edges for k+1 passes, with the shrinking winner
width, both signs of stride and both concatenation orders. The quotient and
residual-width bounds are in Arena.lean. Partial scans use elementary steps.
The proofs do not implement a compressed row manager or establish that an
external planner always chooses the prescribed suffixes. Progress uses a
unit-step fallback. It is not a complexity bound. Trace is stricter about
addresses than the earlier History, which by construction tracks only costs.
The old History alone cannot imply data correctness.

**Execution.** For a list of Bands in a given DAG, the key hypothesis is
a completed Trace ending with exactly the lanes of those bands. Every
Band carries an At proof relating its path to lower-indexed DAG references.
The conclusion concerns play of the actual program defined in Arena.lean.
One proof branch rotates at a virtual edge. The other carries an original
value across a cycle using the private saved unit. The load/store refinement
in Stores.lean has precisely two private payload slots, ram.tmp and flight.
Its instruction set has no external scratch operand. Zero external stores
therefore follows by construction. Metadata, the proof-level traces and
the control stack are not payload. Exact integer equality of total writes
and positive volume is proved before the division corollary.

**Optimality.** Sufficient quantifies over arbitrary initial memories for
a fixed list of permitted write addresses. For each required destination,
choose a memory distinguishing it from its source. This forces membership
in that list. The lower bound allows duplicates and does not depend on
how other computations are performed. It does not claim a per-instance
minimum for an algorithm that inspects payloads before choosing writes.

**Concrete checks.** Regression.lean supplies reduction traces for the
previous shared DAG that exchanges blocks of lengths 1 and 3 and for a
partial relocation with a virtual edge. The resulting statements hold for
arbitrary initial RAM. Examples.lean contains additional specific inputs.
The proofs of the general theorems do not rely on these tests.
