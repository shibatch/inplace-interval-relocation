import Slices
namespace Cycle.Six

def doStage (ss : Slices) (cs : List Call) (m : RAM) :=
  batchRun cs (sliced ss m)

variable {S D : Pieces} {cs : List Call} {I : ES} {ss : Slices}
theorem realize (v : Valid I) (h : Invariant I ss.flatten cs) (m : RAM) :
    doStage ss cs m = stage ss.flatten cs m := by
  have n := (h.partition.map Edge.src).nodup_iff.mpr v.once
  rw [List.map_append] at n
  have d := (ring_perm h.active).1.nodup_iff.mpr (disjoint_parts n).1
  exact congrArg (batchRun cs) (sliced_eq h.active d m)

theorem slice_independence {ts : Slices} (v : Valid I) (h : Trace I S D cs)
    (p : S.Perm ss.flatten) (q : S.Perm ts.flatten) (m : RAM) :
    (doStage ss cs m).data = (doStage ts cs m).data ∧ traffic ss = traffic ts := by
  have inv := (lemma1_rows v h).1
  rw [realize v (reorder inv p),realize v (reorder inv q),traffic_eq,traffic_eq]
  exact independence v (reorder inv p) (p.symm.trans q) m

-- The indices are initial/final memory, logical write counts, maximum
-- live external payload, sum of long-path widths, and last snapshot size.
inductive Execute (K : Nat) : ES → RAM → RAM → Stats → Nat → Nat → Prop where
  | final {S D cs I m} : Trace I S D cs → S.length ≤ K →
    Execute K I m (snapshot S cs m) (snapCost S cs m) 0 S.length
  | reuse {S D cs I m u st total Q} (ss : Slices) : Trace I S D cs →
    S.Perm ss.flatten → (∀ s ∈ ss, s.length ≤ K) →
    Execute K (residual ss.flatten) (doStage ss cs m) u st total Q →
    Execute K I m u
      ⟨volumeOf (stageEdges ss.flatten cs) + st.managed,
        traffic ss + st.scratch,max (peak ss) st.peak⟩
      (sigma S + total) Q

variable {K total Q : Nat} {m u : RAM} {st : Stats}
theorem stages (v : Valid I) (live : RealOnly I) (h : Execute K I m u st total Q) :
    Effect I m u ∧ st.peak ≤ K ∧ Q ≤ K ∧ st.scratch = total + Q ∧
    st.managed ≤ I.length + total ∧ total + Q ≤ I.length := by
  induction h with
  | @final S D cs I m tr fit =>
    have inv := (lemma1_rows v tr).1
    obtain ⟨e,c⟩ := snapshot_core v inv m
    have all : volumeOf I = I.length := by unfold volumeOf; rw [List.filter_eq_self.mpr live]
    have n := (source_partition inv.active).length_eq
    have j := inv.partition.length_eq
    simp only [List.length_append,starts,List.length_map,srcs] at n j
    rw [c,all]
    exact ⟨e,fit,fit,by simp,by simp,by omega⟩
  | @reuse S D cs I m u st total Q ss tr perm fit _ ih =>
    have inv := reorder (lemma1_rows v tr).1 perm
    have rv := residual_valid inv.balance (unique_starts v inv)
    obtain ⟨n,k,t,w,d,j⟩ := ih rv (residual_live _)
    rw [realize v inv] at n
    obtain ⟨a,b⟩ := stage_cost inv live
    have eq := sigma_perm perm
    simp only [traffic_eq]
    exact ⟨stage_correct v live inv n,Nat.max_le.mpr ⟨fits fit,k⟩,t,
      by omega,by omega,by omega⟩

theorem theorem5 (v : Valid I) (live : RealOnly I) (h : Execute K I m u st total Q) :
    Relocates I m u ∧ st.peak ≤ K ∧ Q ≤ K ∧
    st.managed - I.length ≤ total ∧ st.scratch = total + Q ∧
    st.managed + st.scratch ≤ I.length + 2*total + Q ∧
    total ≤ I.length ∧ st.managed ≤ 2*I.length := by
  obtain ⟨e,k,t,w,d,j⟩ := stages v live h
  exact ⟨spec e,k,t,by omega,w,by omega,by omega,by omega⟩

-- Existence of a capacity-respecting partition even for wide intervals.
theorem can_slice (k : 0 < K) (S : Pieces) :
    ∃ ss : Slices, ss.flatten = S ∧ ∀ s ∈ ss, s.length ≤ K := by
  refine ⟨S.map (fun a => [a]),?_,?_⟩
  · induction S <;> simp_all
  · intro s i
    obtain ⟨a,_,rfl⟩ := List.mem_map.mp i
    exact k
end Cycle.Six
