# In-place interval relocation, review 37, Section 5

Lean 4.19.0 with Std. With the pinned toolchain available, run

    lake build
    lake env lean Audit.lean

Earlier.md describes Lemma 1 and Theorem 1. Lemma3.md describes sequential
execution. Full.lean adds the two-row and DFS results. Chapter5Tests.lean imports the new results and reuses the earlier
two-pass exchange. The #guard lines are executable smoke tests only.

## Theorem 2 — Results.lean, Cycle.Plan.theorem2

R counts the submitted records, including identities. Assume positive
normalized widths at most L. Write b = Nat.log2 L + 1 (one at zero).
Sweep.lean bounds the initial label count M by 5R, including virtual moves.
Phase.lean models batched and incomplete passes in either direction.
Pot.lean uses an integer product potential in place of real logarithms.
Bounds.lean proves the invariant for every prefix of Run. The resulting
bounds include at most 20 R b strict phases and P ≤ 410 R² b records.
These constants are loose upper bounds.

Run is a cost projection. Its constructors charge leaves, new path records,
merges and emitted descriptors. Permutations change the view of active labels.
Between deletions the first loser must be at least as wide as the previous
residual. TwoRows.lean proves this requirement from Schedule, using the
maximal scan and a rotation of the edited suffix. See the new results below.
Completion here proves size and width bounds, not a separate
correctness theorem for every sweep pairing. Section 5.3 construction time
is outside the numbered results.

## Lemma 2 — ScaleInput.lean, Scale.lean, Bridge.lean

Cycle.Plan.lemma2 is a forward simulation for any positive integer scale
and the same reduction choices. Normalization, virtual moves, and row
ordering commute with scaling. The scaled run has the same phase, deletion
and record counts. Volume, widths and seeds scale, while height and edge
counts are preserved. See also both_rows, annotations, table_scale,
scaled_ref, expand_scale and guards for the index-addressed representation,
offsets, repetitions, and thresholds. No uniqueness of arbitrary runs is
asserted.

## Theorem 3 — Results.lean and Rank.lean

Cycle.Plan.theorem3 gives h ≤ 1 + 85 R b for active or emitted subpaths
at every run prefix. Cycle.rank_exact proves that a query with h steps
returns the edge at the requested valid rank in the expanded path.
Cycle.next_window proves the lazy output step and remaining range invariant.
The window repeats rank access with fixed state instead of implementing the
paper's DFS stack. It uses at most h descent steps per edge. The word-RAM
interpretation assumes constant-time graph and annotation access and
sufficient word width. Lean checks the abstract steps and state transitions,
not the runtime stack layout, machine overflow, C++ or Vulkan implementation.


## Two-row phase transitions and stack traversal

The main entry points for this extension are Cycle.Plan.theorem2_rows
and Cycle.Plan.theorem3_rows. Audit.lean prints both signatures.

* TwoRows.lean stores both lists with their rightmost positions first.
  Schedule.start permits any pair of permutations. Cycle.Plan.sorted_start specializes it to sorted rows.
  A strict step selects the suffix up to the opposite winner occurrence.
  Full passes preserve order. scan counts strict splices in the last
  incomplete pass, and splice rotates the suffix. transport uses a single
  permutation of old/new pairs to update corresponding occurrences.
  Ties and emissions reset the chain. No previous width is an input to
  Schedule. scan_stop and stopped show that the newly exposed opponent
  is at least as wide as the residual. switch_side gives equality or a
  strict change of side. project derives the older Run invariant for
  either orientation and each finite prefix. theorem2_rows then applies
  the existing size bound.
* DepthFirst.lean implements DFS.tick on indexed DAG nodes. Each frame
  holds four word-sized quantities in the paper's RAM model. A step emits
  a leaf or descends into the intersecting child and retains at most one
  continuation. descend proves the entire child slice agrees with the
  parent interval. Good tracks the concatenated pending output, a bound
  on stack depth, and the sum of remaining lengths times node heights.
  advance strictly decreases this sum. finish and dfs prove termination,
  exact output, at most n*h ticks and at most h live frames throughout.
  Trace records the observations only in the proof. The lazy iterator
  itself retains no output history. An empty range starts with no frames.
* Full.lean combines this with single-rank access and depth bounds. It
  checks a complete two-row exchange, two alternating strict steps and
  a cut inside a repeated pattern with a negative stride.

## Termination and absence of stuck states

Termination.lean, namespace Cycle.Plan.Stop. The only input hypothesis
of termination, any_prefix and completed_plan is Positive ms (every
submitted width is positive). Empty input is allowed. Geometric validity
is still relevant to the meaning of relocation, but unnecessary for
termination of this reduction relation.

* Step exposes one accelerated strict phase, tie or emission. preserve
  and decompose connect Step with the earlier Schedule in both directions.
  start uses the sorted rows after normalization and completion.
* progress constructs a successor for every nonempty pair of rows related
  by permutation. liftPairs transports updated occurrences even with
  duplicate label values. terminal_iff identifies exactly the two empty
  rows as terminal in reachable states.
* decrease uses the sum of active widths of one row, including virtual
  labels. Every legal step strictly decreases this natural number.
  all_finish gives a bound from that sum alone, independent of Theorem 2.
* Finishes k u requires either completion or both a successor and the
  same guarantee with k-1 for EVERY successor. termination uses the
  smaller of the initial width sum and 20 R bits(L) + 5 R, obtained from
  phase_totals. L is the maximum normalized width (zero for an empty
  list), bits(L) = Nat.log2 L + 1. This counts reduction steps, not
  individual contractions inside a batch, instructions or elapsed time.
* any_prefix bounds all finite prefixes, rules out infinite paths and
  proves all continuations finish within the remaining budget.
  completed_plan exhibits existence of a chain ending with both rows
  empty and recovers the record bound for the completed schedule.

These are proofs about the mathematical two-row model. They do not
establish that an arbitrary implementation follows its rules. Schedule
abstracts identities by matched occurrences. Trace requires At and
Annotated for the queried DAG, as in Rank.lean. No correspondence with
compiled code or exact byte counts on a real machine is claimed.
