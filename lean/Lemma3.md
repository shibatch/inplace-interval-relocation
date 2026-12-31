# Sequential Cycle execution in Lean 4

This standalone project accompanies §5.7, Lemma 3 of *Compressed Planning for In-Place Interval Relocation*, review 37. It uses Lean 4.19.0 and Std only. The primary theorem is `Cycle.lemma3_arena` in `Arena.lean`.

## Reproduce

With elan available, run the following from the directory containing this README.

```sh
lake build
```

The toolchain is pinned in lean-toolchain. No Mathlib checkout is required. The build prints the transitive axioms of the main statements. Expect propext, Classical.choice and Quot.sound. There are no admitted proofs, native proof shortcuts or project-specific axioms. To inspect the exact theorem after building, use the following.

```sh
printf 'import Arena\n#print Cycle.lemma3_arena\n#print axioms Cycle.lemma3_arena\n' > Inspect.lean
lake env lean Inspect.lean
```

## Statement

For every graph, completed generation trace and initial memory, let V count nonidentity transfer units. For each emitted root, take its path height including repeat nodes, and let h be the maximum (zero for an empty list). For the compiled program the theorem proves

* exactly V managed stores,
* one startup tick if V is zero,
* if V is positive, V ≤ execution ticks ≤ execution ticks + optional cut-descent visits ≤ 67 V,
* at most 5 h simultaneously live abstract frames.

A tighter intermediate inequality uses 1 + 66 V. The constants are accounting choices for a sequential word RAM. They do not estimate cycles on a CPU or GPU.

## Map from the paper to the formalization

| Paper | Lean declarations | What is checked |
|---|---|---|
| §§3–4, table | Row, At, Band, decode_ref, unique_view | References point to smaller indices. Each reachable index has a unique path view. Sharing is allowed. |
| §4 elementary and accelerated updates | elementary_update, phase_update, phase_width, phase_quotient | Both signs of the stride, slice offsets, quotient and residual width. The repeat field k encodes k+1 occurrences. |
| §4 complete reduction | History, preserve, generated, volume | From leaves, every merge and strict update preserves the weighted real and total edge counts. Emission freezes a group. |
| §5.7 unfolding | root_bound, forest, completed | Concatenation and repeat remain separate nodes. The proof charges even a unary repetition to its parent. For c lanes and N leaves, at most 3N-2c node occurrences and N ≤ 2V. |
| §4.7 reverse program | full, split, lane, full_cost, split_cost, split_exact | Reverse sequence and offset loops. A cut picks the first virtual edge if present and rank zero otherwise. The two ranges omit the cut. The real case saves and restores one unit. A count-one loop shifts a partial body. Empty blocks can cost a skip. |
| §5.7 time and space | seek_bound, replay_cost, lemma3 | One optional annotated descent per lane is also affordable. An entire program replays without rank queries at individual leaves. |
| Replay.lean | iterate_cost, run_cost, execute_cost, verified_cycle | State-passing evaluator, signed addresses, group lanes, private payload, counted operations and high-water mark. The measured time and stores equal the static cost formulas. The static stack bound can overestimate an empty loop. |
| Arena.lean | arena_replay, lemma3_arena | Compiling from the table indices gives the same replay as using their path witnesses. |
| Examples.lean | exchange, openPlan and examples | Concrete histories with shared nodes and a virtual edge. Also checks a mirrored shift and the introductory ABCDE example. |

## Scope and assumptions

* The input is a completed Cycle plan after validation, identity removal and completion. The initial leaves have real mass V and total mass V plus at most V virtual units. This is the counting interface to completion in §4.1, where the virtual count is the size of D minus S (set difference), a subset of D. No bounds on final node counts, number of executed instructions or final stores are assumed.
* History records the cost-relevant projection of the reduction. It allows arbitrary row reordering and any legal width decomposition. A batch updates one loser at a time, reducing the accounting width by q times that loser's width. The offset formulas still use the original W. The theorem covers this larger class of traces. Choosing the rightmost labels, building the initial completion, and proving that a concrete planner always produces a terminating valid history are outside this conditional execution theorem. An immutable final table suffices to witness all references.
* Graph is modeled by a total lookup function. Only reachable rows matter. Path and decode describe denotations, with sharing erased for reasoning. The reference compiler can expand shared structures. No efficient compilation or memory bound for it is asserted. The theorem starts with compiled code available, and charges no construction, normalization or code-loading work. Code can be shared because the semantics counts each dynamic invocation. No separate low-level program or machine-code refinement is claimed.
* Tick and frame counters describe an abstract sequential machine. Word-sized arithmetic, table lookups and one-unit accesses have constant cost. RAM uses a mathematical function for storage. A move costs five ticks, a save or restore four, a skip or control instruction one, plus one loop tick per iteration. Loop address advancement and control take constant work. Optional seek counts nodes using precomputed annotations. Group iteration is charged in the outer loop. A sequence retains its caller frame, a loop reuses one frame across iterations and the group list is streamed. Frame counts describe live control records on this machine, not Lean's runtime stack, allocator, or the cost of evaluating functional memory closures in Lean.
* This original Lemma 3 subproject proves the execution bounds and store count. See README.md for the new correctness results. Lemma 3 alone does not prove equality of the final data with the simultaneous-copy specification for all inputs (Theorem 1), the distinct-destination property, or correctness of the C++ or Vulkan code. Snapshot, Reuse, backend optimizations and parallel time are outside Lemma 3.
