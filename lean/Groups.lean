import Lowering
namespace Cycle.Seven
open Six
-- The caller may partition an emitted list into private cycles or
-- all-real slices. Each save buffer dies before the next call.
def asPiece (c : Call) : Piece :=
  let s := (c.es.headD ⟨0,0,false⟩).src
  ⟨s,s,c.es⟩

theorem as_ok {c : Call} (cl : closed c.es) : (asPiece c).ok := by
  obtain ⟨s,h⟩ := cl
  have ne : c.es ≠ [] := nonempty_path _ _
  refine ⟨ne,?_⟩
  simp only [asPiece]
  cases e : c.es with
  | nil => contradiction
  | cons a l =>
    rw [e] at h
    have j := h.1
    rw [j] at h
    exact h

inductive Group where
  | word (c : Call)
  | band (js : List Job)
def groupRun (g : Graph) : Group → RAM → RAM
  | .word c,m => (run (lane c.path) c.base m).mem
  | .band js,m => snapRun g js (snapSave js m) m
def groupsRun (g : Graph) : List Group → RAM → RAM
  | [],m => m
  | a::l,m => groupsRun g l (groupRun g a m)

inductive Groups (g : Graph) (K : Nat) : List Call → List Group → Prop where
  | nil : Groups g K [] []
  | word {c l z} : Groups g K l z → Groups g K (c::l) (.word c::z)
  | band {cs js l z} : Matches (firstJob g) (cs.map asPiece) js →
    RealOnly (cover cs) → cs.length ≤ K → Groups g K l z →
    Groups g K (cs++l) (.band js::z)

variable {g : Graph} {K : Nat} {cs : List Call} {gs : List Group}
theorem groups_ok (h : Groups g K cs gs) (cl : ∀ c ∈ cs, closed c.es)
    (nd : (dsts (cover cs)).Nodup) (m : RAM) :
    Effect (cover cs) m (groupsRun g gs m) := by
  induction h generalizing m with
  | nil => exact ⟨by simp [cover],fun _ _ => rfl⟩
  | @word c l z _ ih =>
    have n : (dsts c.es ++ dsts (cover l)).Nodup := by simpa [cover,dsts] using nd
    obtain ⟨a,b,_⟩ := disjoint_parts n
    have t := fun d (i : d ∈ l) => cl d (by simp [i])
    exact then_effect (lane_effect c (cl _ (by simp)) a m)
      (ih t b _) nd (batch_effect t b m).1
  | @band cs js l z j _ _ _ ih =>
    have eq : cover (cs++l) = cover cs ++ cover l := by simp [cover]
    rw [eq] at nd ⊢
    have n : (dsts (cover cs) ++ dsts (cover l)).Nodup := by simpa [dsts] using nd
    obtain ⟨a,b,_⟩ := disjoint_parts n
    have t := fun d (i : d ∈ l) => cl d (List.mem_append_right _ i)
    have good : ∀ p ∈ cs.map asPiece, p.ok := by
      intro p i
      obtain ⟨c,hc,rfl⟩ := List.mem_map.mp i
      exact as_ok (cl c (List.mem_append_left _ hc))
    have q : paths (cs.map asPiece) = cover cs := by simp [paths,cover,Function.comp_def,asPiece]
    have f := snap_effect good (by rwa [q]) m
    rw [q,← snapshot_link j] at f
    exact then_effect f (ih t b _) nd (batch_effect t b m).1

theorem same_data {a b m es} (x : Effect es m a) (y : Effect es m b) : a.data = b.data := by
  funext i
  by_cases h : i ∈ dsts es
  · obtain ⟨e,j,rfl⟩ := List.mem_map.mp h
    exact (x.hit _ j).trans (y.hit _ j).symm
  · exact (x.miss _ h).trans (y.miss _ h).symm

-- Both orders are legal when the target and source sets are disjoint.
theorem reverse_order {a b : ES} {m r u : RAM}
    (f : Effect b m r) (s : Effect a r u)
    (n : (dsts (a++b)).Nodup) (p : (dsts a).Perm (srcs a)) :
    Effect (a++b) m u := by
  have q : (b++a).Perm (a++b) := List.perm_append_comm
  exact (then_effect f s ((q.map Edge.dst).nodup_iff.mpr n) p).permute q

theorem balance_paths {I S} (v : Valid I) (h : Invariant I S cs) :
    (dsts (paths S)).Perm (srcs (paths S)) := by
  have d := (h.partition.map Edge.dst).nodup_iff.mpr (v.perm.nodup_iff.mp v.once)
  rw [List.map_append] at d
  have p := (batch_effect h.cycles (disjoint_parts d).2.1 ⟨fun _ => 0,0⟩).1
  have q := (h.partition.map Edge.dst).trans (v.perm.symm.trans (h.partition.map Edge.src).symm)
  rw [List.map_append,List.map_append] at q
  have r := (List.perm_append_comm.trans q).trans List.perm_append_comm
  have cancel {x y t : List Int} (e : (t++x).Perm (t++y)) : x.Perm y := by
    induction t with
    | nil => exact e
    | cons _ _ ih => exact ih e.cons_inv
  exact cancel (r.trans (p.symm.append_right _))
end Cycle.Seven
