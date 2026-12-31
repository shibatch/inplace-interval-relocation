import Acceleration
namespace Cycle
variable {S D : Pieces} {I : ES} {cs : List Call}

-- Explicit first-return corollary. The interior is exactly the source
-- sequence minus its first point, since all paths are nonempty walks.
theorem first_return (v : Valid I) (h : Trace I S D cs) {a : Piece} (ha : a ∈ S) :
    a.ok ∧ a.s ∈ starts S ∧ a.d ∈ starts S ∧
    (∀ x ∈ (srcs a.es).tail, x ∉ starts S) ∧
    (∀ e ∈ a.es, e ∈ I) := by
  obtain ⟨j,_,nd,_⟩ := lemma1_rows v h
  refine ⟨j.active a ha,List.mem_map_of_mem ha,
    j.balance.mem_iff.mpr (List.mem_map_of_mem ha),?_,?_⟩
  · intro x hx hxs
    have i : x ∈ insides S :=
      List.mem_flatten.mpr ⟨_,List.mem_map_of_mem ha,hx⟩
    exact (disjoint_parts (disjoint_parts nd).1).2.2 x hxs i
  · intro e he
    have i : e ∈ paths S := List.mem_flatten.mpr ⟨_,List.mem_map_of_mem ha,he⟩
    exact j.partition.subset (List.mem_append_left _ i)

-- For the two nonempty row operations the active length strictly drops.
theorem shorter_splice {l a r b u w : Pieces}
    (h : Trace I (l++a++r++b) (u++b++w++a) cs)
    (width : a.length = b.length) (nz : 0 < a.length) :
    (l++a.zipWith join b++r).length < (l++a++r++b).length := by
  have eq := congrArg List.length (row_contract (rows_ok h) width).2
  simp only [starts,List.length_map,List.length_append] at eq ⊢
  omega

theorem shorter_emit (S a : Pieces) (nz : 0 < a.length) :
    S.length < (S++a).length := by simp [nz]

-- Input interface after normalization. Vectors of real and virtual
-- edges are kept separate, allowing direct statements on real requests.
structure Completion (req virt : ES) : Prop where
  live : ∀ e ∈ req, e.live = true
  artificial : ∀ e ∈ virt, e.live = false
  normalized : ∀ e ∈ req, e.src ≠ e.dst
  unique : (srcs (req++virt)).Nodup
  bijective : (srcs (req++virt)).Perm (dsts (req++virt))

variable {req virt : ES}
theorem valid_complete (c : Completion req virt) : Valid (req++virt) := by
  refine ⟨c.bijective,c.unique,?_⟩
  intro e he real
  rcases List.mem_append.mp he with a|b
  · exact c.normalized e a
  · rw [c.artificial e b] at real
    contradiction

theorem filter_complete (c : Completion req virt) :
    (req++virt).filter Edge.live = req := by
  rw [List.filter_append,List.filter_eq_self.mpr c.live]
  have z : virt.filter Edge.live = [] := by
    apply List.eq_nil_iff_forall_not_mem.mpr
    intro e he
    obtain ⟨i,r⟩ := List.mem_filter.mp he
    rw [c.artificial e i] at r
    contradiction
  simp [z]

-- Machine and Op expose no external payload workspace. Only write
-- instructions modify the managed array. Saved values and moves in
-- flight reside in the two private fields ram.tmp and flight.
def externalStores (ops : List Op) :=
  ops.countP (fun op => match op with
    | .load _ | .write _ | .remember | .recall => false)

theorem no_external (xs) : externalStores xs = 0 := by
  induction xs with
  | nil => rfl
  | cons a xs ih => cases a <;> simpa [externalStores] using ih

theorem main_guarantee {g : Graph} {ys : Bands g} (c : Completion req virt)
    (h : Trace (req++virt) [] [] (calls ys)) :
    let b := program ys
    let t := stream b
    (∀ m : RAM, (∀ e ∈ req, (play b m).mem.data e.dst = m.data e.src) ∧
      (∀ x ∉ dsts req, (play b m).mem.data x = m.data x) ∧
      (play b m).count = req.length) ∧
    (targets t).Perm (dsts req) ∧ (targets t).Nodup ∧
    (∀ u, (evalOps t u).ram = (play b u.ram).mem) ∧
    externalStores t = 0 ∧
    (targets t).length + externalStores t = req.length ∧
    (0 < req.length → ((targets t).length + externalStores t) / req.length = 1) ∧
    (∀ ws, Sufficient (req++virt) ws → req.length ≤ ws.length) := by
  obtain ⟨a,p,e,l⟩ := theorem1_rows (valid_complete c) h
  have f := filter_complete c
  unfold volumeOf at a l
  rw [f] at p l
  have nd : (dsts (req++virt)).Nodup := c.bijective.nodup_iff.mp c.unique
  have q : (dsts req).Nodup := by
    rw [show dsts (req++virt) = dsts req ++ dsts virt from List.map_append] at nd
    exact (disjoint_parts nd).1
  refine ⟨?_,p,p.nodup_iff.mpr q,e,no_external _,?_,?_,l⟩
  · intro m
    obtain ⟨⟨hit,miss⟩,count⟩ := a m
    rw [f] at miss count
    exact ⟨fun edge i => hit edge (List.mem_append_left _ i) (c.live edge i),miss,count⟩
  · rw [no_external,Nat.add_zero,p.length_eq]; simp [dsts]
  · intro n
    rw [no_external,Nat.add_zero,p.length_eq]
    simpa [dsts] using Nat.div_self n
end Cycle
#print axioms Cycle.first_return
#print axioms Cycle.main_guarantee
