# Lean proofs for in-place interval relocation

This project accompanies Sections 5–7 and Appendix B, “How the Lean proofs relate to the paper,” of [*Compressed Planning for In-Place Interval Relocation*](https://arxiv.org/abs/2612.41375). It uses Lean 4.19.0 and its standard library (`Std`). There are no external Lake dependencies.

## Build and inspect the proofs

Run these commands from the repository root with Lean and Lake available. The [toolchain file](lean-toolchain) selects Lean 4.19.0 when using elan.

```sh
cd lean
lake build
lake env lean Audit.lean
```

The build checks the proof modules and examples. [Audit.lean](Audit.lean) is a separate check. It prints selected theorem statements with their hypotheses and reports the transitive axiom dependencies of 121 declarations. The reported dependencies are subsets of `propext`, `Classical.choice` and `Quot.sound`.

## Guide to Appendix B

Each link opens the file defining the indicated declaration. [Audit.lean](Audit.lean) lists the fully qualified names.

| Paper | What the proof establishes | Entry points |
| --- | --- | --- |
| Lemma 1 and Theorem 1 | Row splices and emissions partition the completed edges. A valid completed trace delivers the requested values and writes each required destination once. | [`Trace`, `lemma1_rows`, `batched_equals_elementary`](Acceleration.lean), [`first_return`, `main_guarantee`](Guarantees.lean) |
| Theorem 2 and Lemma 2 | Every branch terminates. Projecting the two row orders gives a size bound, and scaling preserves the reduction choices. | [`terminal_iff`, `termination`](Termination.lean), [`Schedule`, `project`, `theorem2_rows`](TwoRows.lean), [`lemma2`](Scale.lean) |
| Theorem 3 and Lemma 3 | Height bounds support rank queries and stack traversal. Given a construction history, the replay bound covers work and stack depth after compilation. | [`theorem3_rows`](Full.lean), [`DFS.dfs`](DepthFirst.lean), [`History`](Cycle.lean), [`lemma3_arena`](Arena.lean) |
| Theorems 4 and 5 | Snapshot counts saved starts, including virtual sources. Reuse composes stages and distinguishes cumulative scratch writes from peak capacity. | [`theorem4`](Snapshot.lean), [`slice_independence`, `theorem5`](Chapter6.lean), [`first_boundary`](Stopping.lean) |
| Theorem 6 | Given the correspondence between a stage trace, indexed templates and lane invocations, the compiled program relocates the data within the stated size and generation bounds. | [`theorem6`](Image7.lean), [`fusion`](Fusion.lean), [`replace_block`](Widen7.lean) |
| Section 7.4 | Blocking a recognized chain preserves scalar results and protected scratch when the caller supplies valid free intervals. | [`loop_ok`](Partition7.lean), [`budget`](Ledger.lean) |
| Section 7.5 | Static counts and scratch extent agree with recursive invocation semantics. Width classification describes the inputs reaching a shared node. | [`measure_eq`, `peak_exact`](Metrics.lean), [`fixed`, `mixed`](Mixed.lean) |

## Scope and further reading

The proofs use separate models for the order of moves, reduction cost and execution of compiled blocks. They assume the interfaces between those models. They do not establish end-to-end refinement from raw input intervals to machine code or verify the C++ implementation, the Vulkan implementation or GPU synchronization.

The development notes below describe successive stages of the formalization. Their references to review 37 identify the draft used during development. The table above follows Appendix B of review 38.

- **Section 5** covers [reduction and correctness](Earlier.md), [size, scaling, traversal and termination](Chapter5.md) and [sequential replay](Lemma3.md).
- **Section 6** covers [bounded scratch, slicing and reuse](Chapter6.md).
- **Section 7** covers [compilation and fusion](Chapter7.md) and [loop blocking, transfer counts and width propagation](Chapter7Extended.md).
