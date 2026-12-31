import Ledger
import MoreTests
import SevenTests
import Widen7
import SixTests
import Stopping
import Termination
import Full
import Chapter5Tests
import Progress
import Regression
#check Cycle.lemma1_rows
#check Cycle.main_guarantee
#print axioms Cycle.lemma1_rows
#print axioms Cycle.first_return
#print axioms Cycle.row_contract
#print axioms Cycle.row_emit
#print axioms Cycle.progress
#print axioms Cycle.finishable
#print axioms Cycle.entire_pass
#print axioms Cycle.batched_equals_elementary
#print axioms Cycle.split_ok
#print axioms Cycle.theorem1_rows
#print axioms Cycle.main_guarantee
#print axioms Cycle.lower
#print axioms Cycle.lemma3_arena
#print axioms Cycle.Tests.rot_trace
#print axioms Cycle.Tests.part_trace
#check Cycle.Plan.theorem2
#check Cycle.Plan.lemma2
#check Cycle.Plan.theorem3
#print axioms Cycle.Plan.phase_count
#print axioms Cycle.Plan.safe
#print axioms Cycle.Plan.completion
#print axioms Cycle.Plan.theorem2
#print axioms Cycle.Plan.lemma2
#print axioms Cycle.Plan.both_rows
#print axioms Cycle.Plan.table_scale
#print axioms Cycle.Plan.expand_scale
#print axioms Cycle.Plan.theorem3
#print axioms Cycle.rank_exact
#print axioms Cycle.next_window
#print axioms Cycle.Plan.Tests.four
#check Cycle.Plan.theorem2_rows
#check Cycle.Plan.theorem3_rows
#check Cycle.DFS.dfs
#print axioms Cycle.Plan.sorted_start
#print axioms Cycle.Plan.switch_side
#print axioms Cycle.Plan.project
#print axioms Cycle.Plan.theorem2_rows
#print axioms Cycle.DFS.descend
#print axioms Cycle.DFS.advance
#print axioms Cycle.DFS.finish
#print axioms Cycle.DFS.dfs
#print axioms Cycle.Plan.theorem3_rows
#print axioms Cycle.Plan.Tests.two_rows
#print axioms Cycle.Plan.Tests.alternating
#check Cycle.Plan.Stop.termination
#check Cycle.Plan.Stop.any_prefix
#check Cycle.Plan.Stop.completed_plan
#print axioms Cycle.Plan.Stop.preserve
#print axioms Cycle.Plan.Stop.decompose
#print axioms Cycle.Plan.Stop.progress
#print axioms Cycle.Plan.Stop.terminal_iff
#print axioms Cycle.Plan.Stop.decrease
#print axioms Cycle.Plan.Stop.all_finish
#print axioms Cycle.Plan.Stop.no_infinite
#print axioms Cycle.Plan.Stop.normalized_valid
#print axioms Cycle.Plan.Stop.termination
#print axioms Cycle.Plan.Stop.any_prefix
#print axioms Cycle.Plan.Stop.completed_plan

namespace Cycle.Plan.Stop
example : Finishes 0 (start []) := by
  have h := termination (ms:=[]) (by simp [Positive])
  simpa [budget,limit] using h
example : Finishes (budget [⟨7,7,1⟩]) (start [⟨7,7,1⟩]) :=
  termination (by simp [Positive])
example (n : Nat) : Finishes (budget [⟨0,3,n+1⟩]) (start [⟨0,3,n+1⟩]) :=
  termination (by simp [Positive])
example : Finishes (budget Tests.input) (start Tests.input) :=
  termination (by simp [Positive,Tests.input])
end Cycle.Plan.Stop
#check Cycle.Six.theorem4
#check Cycle.Six.theorem5
#check Cycle.Six.slice_independence
#check Cycle.Six.closed_result
#print axioms Cycle.Six.theorem4
#print axioms Cycle.Six.amplification
#print axioms Cycle.Six.stage_correct
#print axioms Cycle.Six.residual_valid
#print axioms Cycle.Six.disjoint_lanes
#print axioms Cycle.Six.slice_independence
#print axioms Cycle.Six.slots_count
#print axioms Cycle.Six.fits
#print axioms Cycle.Six.sliced_eq
#print axioms Cycle.Six.stage_count
#print axioms Cycle.Six.snapshot_count
#print axioms Cycle.Six.stages
#print axioms Cycle.Six.theorem5
#print axioms Cycle.Six.managed_lower
#print axioms Cycle.Six.first_boundary
#print axioms Cycle.Six.reach_threshold
#print axioms Cycle.Six.exists_schedule
#print axioms Cycle.Six.closed_result
#print axioms Cycle.Six.twoStages
#check Cycle.Seven.theorem6
#check Cycle.Seven.make_ok
#check Cycle.Seven.with_drivers
#check Cycle.Seven.same_as_six
#check Cycle.Seven.same_as_snapshot
#print axioms Cycle.Seven.memo
#print axioms Cycle.Seven.cut_correct
#print axioms Cycle.Seven.fusion
#print axioms Cycle.Seven.exact_union
#print axioms Cycle.Seven.replace_block
#print axioms Cycle.Seven.specialize_width
#print axioms Cycle.Seven.snapshot_link
#print axioms Cycle.Seven.slices_link
#print axioms Cycle.Seven.groups_ok
#print axioms Cycle.Seven.terminal_ok
#print axioms Cycle.Seven.intermediate_ok
#print axioms Cycle.Seven.equivalent
#print axioms Cycle.Seven.same_as_six
#print axioms Cycle.Seven.same_as_snapshot
#print axioms Cycle.Seven.prepass
#print axioms Cycle.Seven.private_ok
#print axioms Cycle.Seven.make_ok
#print axioms Cycle.Seven.table_ok
#print axioms Cycle.Seven.program_size
#print axioms Cycle.Seven.fill_ok
#print axioms Cycle.Seven.inst_ok
#print axioms Cycle.Seven.assembled
#print axioms Cycle.Seven.theorem6
#print axioms Cycle.Seven.uniform
#print axioms Cycle.Seven.coverage
#print axioms Cycle.Seven.with_drivers
#print axioms Cycle.Seven.Tests.certified
#check Cycle.Seven.Tile.loop_ok
#check Cycle.Seven.Tile.Tile.equivalent
#check Cycle.Seven.Tile.bill
#check Cycle.Seven.Tile.site_width
#check Cycle.Seven.Flow.measure_eq
#check Cycle.Seven.Flow.peak_exact
#check Cycle.Seven.Flow.mixed
#check Cycle.Seven.Flow.fixed
#print axioms Cycle.Seven.Tile.Tile.next
#print axioms Cycle.Seven.Tile.Tile.scalar_safe
#print axioms Cycle.Seven.Tile.Tile.wide_safe
#print axioms Cycle.Seven.Tile.Tile.equivalent
#print axioms Cycle.Seven.Tile.Tile.accounting
#print axioms Cycle.Seven.Tile.checked
#print axioms Cycle.Seven.Tile.largest
#print axioms Cycle.Seven.Tile.shared_iff
#print axioms Cycle.Seven.Tile.loop_ok
#print axioms Cycle.Seven.Tile.bill
#print axioms Cycle.Seven.Tile.ledger
#print axioms Cycle.Seven.Tile.budget
#print axioms Cycle.Seven.Tile.site_width
#print axioms Cycle.Seven.Tile.protected_space
#print axioms Cycle.Seven.Flow.exact_mixed
#print axioms Cycle.Seven.Flow.propagate
#print axioms Cycle.Seven.Flow.stable
#print axioms Cycle.Seven.Flow.width_exact
#print axioms Cycle.Seven.Flow.recursive_count
#print axioms Cycle.Seven.Flow.measure_eq
#print axioms Cycle.Seven.Flow.classes
#print axioms Cycle.Seven.Flow.peak_exact
#print axioms Cycle.Seven.Flow.fixed
#print axioms Cycle.Seven.Flow.mixed
#print axioms Cycle.Seven.Flow.generic_calls
#print axioms Cycle.Seven.Flow.linear_visits
