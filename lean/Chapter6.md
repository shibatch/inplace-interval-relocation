# In-place interval relocation, review 37, Sections 5 and 6

Lean 4.19.0 and Std only. With the pinned toolchain installed, run

    lake build
    lake env lean Audit.lean

Chapter5.md describes the previous project, including termination.
The new declarations are in Cycle.Six. All previously checked modules
are retained. Audit.lean checks the main signatures and prints axioms.

## Section 6.2 — Theorem 4, Single snapshot

Snapshot.lean: theorem4 starts with Completion req virt and a Section 5
Trace at an arbitrary stopping point with S.length ≤ K. Each Piece is
one lane of an interval path. V = req.length and Q = S.length. save
collects all Q starting values before restore reads any of them. The
executor visits each remaining path backwards, takes the first operand
from the saved list, skips virtual stores and executes emitted cycles
through batchRun. The result specifies every requested destination,
all other addresses, payload peak and exact logical write counts.
For V > 0, amplification in Stopping.lean gives the ratio identity by
cross multiplication so no fractional part is lost to integer division.

## Section 6.3 — Theorem 5, Reuse and independence

* Rotation.lean cuts a path at its last edge and redirects the saved
  operand to the start. A one-edge path has a disabled closing store.
  residual drops identities. residual_valid shows the remaining
  translations form another normalized permutation.
* Reuse.lean proves the stage composition rule, including the case in
  which the provisional store is already final. disjoint_lanes and
  independence cover arbitrary orders of unit lanes.
* Slices.lean implements per-slice save and restore. Each buffer holds
  one payload per long lane and none for singleton lanes. slots_count
  counts occupied entries. sliced_eq proves agreement with lane rotations.
  A fresh buffer is live only during its own slice. Option tags, indices
  and path references are metadata, as in the paper.
* Chapter6.lean: slice_independence compares any two partitions and
  orders, including different slice sizes. Theorem5 (Lean name theorem5)
  applies to every finite Execute derivation on a Valid, RealOnly edge
  list. The final stage is Snapshot. Stages count sigma once per long
  lane at each stage, so a width-w long path contributes w. The proof
  gives correctness, peak ≤ K, W_T = sigma + Q, W_D ≤ V + sigma,
  W ≤ V + 2 sigma + Q, sigma ≤ V and W_D ≤ 2V. The intermediate
  stages permit no virtual edges in this theorem.
* Accounting.lean relates the managed counts to enabled stores in
  reverse walks and the existing Cycle executor counts. managed_lower
  proves V ≤ W_D, justifying natural subtraction in the excess bound.
* Stopping.lean: closed_result supplies a witness for every positive
  capacity and finite threshold list. It uses the unit-row progress
  lemma to reach a state of length at most each threshold, then a
  capacity-respecting partition. first_boundary proves the arithmetic
  rule for clipping a batch separately. WithLimits allows any legal
  stopping state below the limit. It does not enforce the earliest
  boundary of a particular accelerated scheduler. Correctness holds
  for all those cuts, including the first one.
* SixTests.lean exercises partial relocation with a saved virtual source,
  a two-stage four-unit rotation (5 managed, 3 scratch, peak 2), changed
  slice order and removal of a residual identity.

## Scope

The proofs use the earlier unit-level mathematical Trace and RAM semantics,
with normalized inputs. They quantify over lengths, memory values, cuts,
and finite schedules. No equivalence to a particular C++ or Vulkan
binary, compressed planner implementation, or GPU synchronization model
is asserted. Physical allocator behavior and transfer calls are outside
logical payload accounting. Section 6.4's unnumbered wave discussion is
not part of Theorems 4 and 5.
