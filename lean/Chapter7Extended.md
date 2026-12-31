# In-place interval relocation, review 37 — Sections 7.4 and 7.5

Lean 4.19.0, Std only. Run from this directory with the pinned toolchain.

    lake build
    lake env lean Audit.lean

Chapter7.md, Chapter6.md and Chapter5.md document the earlier project.
The former scope exclusions for blocking, width propagation and counting
are addressed below. All new declarations are under Cycle.Seven.

## Loop blocking (Tile namespace)

Tile.lean describes a recognized chain of k >= 2 moves in b positive
iterations of width w > 0. The table stores the lowest address per band.
For negative stride, the first iteration starts at the high end.
scalar enumerates the original instructions. blocked uses saveRange,
the widened middle and restoreRange from the previous RAM model.
Geometry.lean proves safety of both read orders. Blocking.lean compares
the data functions at every address for arbitrary initial memory.
The band test includes the extra source at the far end.

Capacity.lean models each caller's free interval and their intersection
with [0,K). Failed checks, excessive chain lengths, mixed or unused
widths and singleton tiles use the original scalar commands. Partition7
splits a loop at the maximal number of iterations fitting in the shared
space (or singletons if none fit). Tile.loop_ok proves equality for the
entire loop and preservation of private and protected scratch values.
Ledger.lean proves the managed and scratch write totals, the call counts
bk or k+1, and the Section 6 budget inequality with cumulative extra
saves. Hc is an input to this inequality. No equality of dead scratch
contents is assumed or required.

## Transfer counting and width propagation (Flow namespace)

Demand.lean defines a fixed-size entry with invocation count, sum of
widths, largest width and the earlier unused/fixed/mixed tag. The largest
width matters for scratch high-water marks when bindings differ.
Propagate.lean seeds every entry and pushes data down a topologically
numbered graph, in decreasing index order. Both sequence edges are
processed even when they coincide. Rebinding precedes multiplication.
Zero iterations add neither widths nor calls.

Dynamic.lean supplies an independent recursive semantics charging any
node at any invocation width. Metrics.lean proves measure_eq for every
selection of transfer calls or bytes, classes for C = CD + CT + CP,
and peak_exact for both operands, including scratch reads. peak_exact
characterizes the maximum by equivalence for every capacity K.
Mixed.lean proves unused/fixed/mixed classification against width lists
and relates the fixed and mixed cases to recursive observations.
The tag describes incoming widths. A move's own binding takes effect
at the leaf. Tile.site_width connects this result to the blocking guard.
generic_calls relates the erased indexed reverse compiler to real-edge
counts. linear_visits bounds row visits plus child updates by 3n, plus
root initialization and a constant number of linear metric scans.

The functions use persistent maps as a model of indexed RAM. Logical
constant-time access and sufficient counter width are assumed. No Lean
runtime complexity claim is made. MoreTests.lean checks shared children,
a zero-trip loop, scratch and private transfers, a billion repetitions,
both stride signs, a short tail, mixed-width fallback and unsafe bands.

## Boundary of the results

These proofs concern structured scalar chains and ordered program DAGs.
They do not verify a C++ pattern matcher, a GPU memory model, or a
binary. The scheduler must supply genuinely free intervals. The proofs
check intersection, capacity and preservation outside those intervals,
not liveness inference by a particular scheduler. The count graph retains
operand spaces, scratch offsets, bindings and multiplicities, erasing
managed displacements that do not change these statistics. The program
counter and tile compiler are verified at these interfaces. Translation
of every backend instruction into them is not certified.
