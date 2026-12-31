import Termination
namespace Cycle.Six
variable {I : ES} {S D : Pieces} {cs : List Call}

-- One slot per active unit, including virtual starts. Pairing the saved
-- value with the path is just a positional zip of two arrays.
def save (S : Pieces) (m : RAM) := S.map (fun a => m.data a.s)
def restore : Pieces → List Nat → RAM → RAM
  | a::l, x::xs, m =>
    let r := restore l xs m
    match a.es with
    | [] => r
    | e::es => store (back es r) e x
  | _,_,m => m

theorem internal {s d : Int} {es} (w : Walk s es d) :
    ∀ x ∈ (srcs es).tail, x ∈ dsts es := by
  induction es generalizing s with
  | nil => simp [srcs]
  | cons e l ih =>
    obtain ⟨_,w⟩ := w
    intro x h
    change x ∈ srcs l at h
    change x ∈ e.dst :: dsts l
    cases l with
    | nil => contradiction
    | cons f fs =>
      rcases List.mem_cons.mp h with rfl|j
      · exact List.mem_cons.mpr (.inl w.1.symm)
      · exact List.mem_cons_of_mem _ (ih w x j)

theorem snap_effect (good : ∀ a ∈ S, a.ok) (nd : (dsts (paths S)).Nodup)
    (m : RAM) : Effect (paths S) m (restore S (save S m) m) := by
  induction S with
  | nil => exact ⟨by simp [paths],fun _ _ => rfl⟩
  | cons a l ih =>
    have eq : paths (a::l) = a.es ++ paths l := rfl
    rw [eq] at nd ⊢
    obtain ⟨nz,w⟩ := good a (by simp)
    cases z : a.es with
    | nil => contradiction
    | cons e es =>
      rw [z] at w nd
      have d := internal w
      obtain ⟨se,w⟩ := w
      rw [show dsts ((e::es) ++ paths l) = dsts (e::es) ++ dsts (paths l) from List.map_append] at nd
      obtain ⟨n,t,dis⟩ := disjoint_parts nd
      obtain ⟨ne,ns⟩ := List.nodup_cons.mp n
      let r := restore l (save l m) m
      have rest : Effect (paths l) m r := ih (fun b hb => good b (by simp [hb])) t
      -- Only the first operand changes from the current memory to scratch.
      have same (x) (h : x ∈ dsts (e::es)) := rest.miss x (dis x h)
      have tail := back_effect w ns ne r
      have combined : Effect (es ++ paths l) m (back es r) := by
        constructor
        · intro f hf
          rcases List.mem_append.mp hf with i|i
          · rw [tail.hit f i]
            unfold value
            rw [same _ (d _ (List.mem_map_of_mem i)),
                same _ (List.mem_cons_of_mem _ (List.mem_map_of_mem i))]
          · rw [tail.miss,rest.hit f i]
            exact fun h => dis _ (List.mem_cons_of_mem _ h) (List.mem_map_of_mem i)
        · intro x hx
          simp only [dsts,List.map_append,List.mem_append,not_or] at hx
          rw [tail.miss x hx.1,rest.miss x hx.2]
      have fresh : e.dst ∉ dsts (es ++ paths l) := by
        rw [show dsts (es ++ paths l) = dsts es ++ dsts (paths l) from List.map_append]
        exact fun h => (List.mem_append.mp h).elim ne (dis _ (List.mem_cons_self ..))
      simp only [save,List.map_cons,restore,z,se]
      exact store_effect combined fresh

structure Stats where
  managed : Nat
  scratch : Nat
  peak : Nat

def snapshot (S : Pieces) (cs : List Call) (m : RAM) :=
  batchRun cs (restore S (save S m) m)

def snapCost (S : Pieces) (cs : List Call) (m : RAM) : Stats :=
  ⟨volumeOf (paths S) + volumeOf (cover cs),(save S m).length,(save S m).length⟩

theorem snapshot_core (v : Valid I) (h : Invariant I S cs) (m : RAM) :
    Effect I m (snapshot S cs m) ∧
    snapCost S cs m = ⟨volumeOf I,S.length,S.length⟩ := by
  have nd := (h.partition.map Edge.dst).nodup_iff.mpr (v.perm.nodup_iff.mp v.once)
  have n : (dsts (paths S) ++ dsts (cover cs)).Nodup := by simpa [dsts] using nd
  obtain ⟨a,b,_⟩ := disjoint_parts n
  obtain ⟨p,t⟩ := batch_effect h.cycles b (restore S (save S m) m)
  refine ⟨(then_effect (snap_effect h.active a m) t nd p).permute h.partition,?_⟩
  have eq : volumeOf (paths S ++ cover cs) = volumeOf I :=
    (h.partition.filter Edge.live).length_eq
  simp [snapCost,save,← vol_append,eq]

theorem theorem4 {req virt : ES} {K : Nat} (c : Completion req virt)
    (h : Trace (req++virt) S D cs) (fit : S.length ≤ K) (m : RAM) :
    let r := snapshot S cs m
    let w := snapCost S cs m
    (∀ e ∈ req, r.data e.dst = m.data e.src) ∧
    (∀ x ∉ dsts req, r.data x = m.data x) ∧
    w.peak ≤ K ∧ w.managed = req.length ∧ w.scratch = S.length ∧
    w.managed + w.scratch = req.length + S.length := by
  have v := valid_complete c
  obtain ⟨a,b⟩ := snapshot_core v (lemma1_rows v h).1 m
  obtain ⟨hit,miss⟩ := spec a
  unfold volumeOf at b
  rw [filter_complete c] at b miss
  dsimp only
  rw [b]
  exact ⟨fun e i => hit e (List.mem_append_left _ i) (c.live e i),miss,fit,rfl,rfl,rfl⟩
end Cycle.Six
