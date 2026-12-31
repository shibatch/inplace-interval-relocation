import Reduction
namespace Cycle

abbrev Pieces := List Piece
variable {I : ES} {S D : Pieces} {cs : List Call}

-- Both lists below are in packed order. Physical addresses are the
-- elements of the axis. They need not be consecutive.
structure Rows (I : ES) (S D : Pieces) (cs : List Call) : Prop where
  steps : Reduce I S cs
  same : S.Perm D
  axis : starts S = stops D

theorem cancelPerm {a b c : Pieces} (h : (a++b).Perm (a++c)) : b.Perm c := by
  induction a with
  | nil => exact h
  | cons x a ih => exact ih h.cons_inv

theorem pull (a b c : Pieces) :
    (a ++ b ++ c).Perm (b ++ (a ++ c)) := by
  rw [← List.append_assoc b]
  exact List.perm_append_comm.append_right _

theorem pairs {a b rest : Pieces} (h : Reduce I (a++b++rest) cs)
    (align : stops a = starts b) :
    Reduce I (a.zipWith join b ++ rest) cs := by
  induction a generalizing b rest with
  | nil =>
    cases b with
    | nil => exact h
    | cons => simp [starts,stops] at align
  | cons x a ih =>
    cases b with
    | nil => simp [starts,stops] at align
    | cons y b =>
      obtain ⟨mid,tail⟩ := List.cons.inj align
      have t : Reduce I (x :: y :: (a++b)++rest) cs := by
        exact h.reorder (((List.perm_middle.cons x)).append_right rest)
      have u : Reduce I (join x y :: (a++b)++rest) cs :=
        Reduce.contract (rest:=(a++b)++rest) t mid
      have v : Reduce I (a++b++(join x y::rest)) cs := u.reorder List.perm_middle.symm
      exact (ih v tail).reorder List.perm_middle

theorem endpoints (a b : Pieces) (align : stops a = starts b) :
    starts (a.zipWith join b) = starts a ∧ stops (a.zipWith join b) = stops b := by
  induction a generalizing b with
  | nil => cases b <;> simp [starts,stops] at *
  | cons x a ih =>
    cases b with
    | nil => simp [starts,stops] at align
    | cons y b =>
      obtain ⟨l,r⟩ := ih b (List.cons.inj align).2
      exact ⟨congrArg (x.s :: ·) l,congrArg (y.d :: ·) r⟩

-- Select a predecessor slice A and successor slice B. For an unequal
-- contraction the longer label is split into a retained prefix and a
-- tail of exactly the shorter width, so the same proof handles both
-- strict directions and the equal-length merge.
theorem row_contract {l a r b u w : Pieces}
    (h : Rows I (l++a++r++b) (u++b++w++a) cs)
    (width : a.length = b.length) :
    Rows I (l++a.zipWith join b++r) (u++a.zipWith join b++w) cs ∧
    starts (l++a++r++b) = starts (l++a.zipWith join b++r) ++ starts b := by
  have z := h.axis
  simp only [starts,stops,List.map_append] at z
  have len : (starts (l++a++r)).length = (stops (u++b++w)).length := by
    have n := h.same.length_eq
    simp only [starts,stops,List.length_map,List.length_append] at *
    omega
  have eq : starts (l++a++r) ++ starts b = stops (u++b++w) ++ stops a := by
    simpa only [starts,stops,List.map_append] using z
  obtain ⟨remain,align⟩ := List.append_inj eq len
  obtain ⟨src,dst⟩ := endpoints a b align.symm
  have left : (l++a++r++b).Perm (a++b++(l++r)) := by
    apply ((pull l a r).append_right b).trans
    rw [List.append_assoc a (l++r) b,List.append_assoc a b (l++r)]
    exact List.perm_append_comm.append_left _
  have right : (u++b++w++a).Perm (a++b++(u++w)) := by
    rw [List.append_assoc a]
    exact List.perm_append_comm.trans ((pull u b w).append_left a)
  have rest := cancelPerm (left.symm.trans (h.same.trans right))
  have red := pairs (h.steps.reorder left) align.symm
  refine ⟨⟨red.reorder (pull _ _ _).symm,
    (pull _ _ _).trans ((rest.append_left _).trans (pull _ _ _).symm), ?_⟩,?_⟩
  · unfold starts stops at *
    simp only [List.map_append,src,dst] at *
    exact remain
  · unfold starts at *
    simp only [List.map_append,src]

-- The matching-label case. "label" records the unrolled calls for the
-- common suffix. The loop closure is deduced from the two row orders.
theorem emit_list {a : Pieces} {label : List Call}
    (h : Reduce I (a++S) cs) (cl : starts a = stops a)
    (eq : label.map Call.es = a.map Piece.es) :
    Reduce I S (label ++ cs) := by
  induction a generalizing label cs S with
  | nil => simp at eq; subst label; exact h
  | cons x a ih =>
    cases label with
    | nil => simp at eq
    | cons c ds =>
      obtain ⟨loop,t⟩ := List.cons.inj cl
      obtain ⟨e,w⟩ := List.cons.inj eq
      have r : Reduce I (a++x::S) cs := h.reorder List.perm_middle.symm
      exact Reduce.emit c (ih (S:=x::S) r t w) loop e

theorem row_emit {a : Pieces} {label : List Call}
    (h : Rows I (S++a) (D++a) cs)
    (eq : label.map Call.es = a.map Piece.es) :
    Rows I S D (label++cs) := by
  have p : S.Perm D :=
    cancelPerm (List.perm_append_comm.trans (h.same.trans List.perm_append_comm))
  have z : starts S ++ starts a = stops D ++ stops a := by
    simpa [starts,stops] using h.axis
  obtain ⟨remain,align⟩ := List.append_inj z (by simpa [starts,stops] using p.length_eq)
  exact ⟨emit_list (h.steps.reorder List.perm_append_comm) align eq,p,remain⟩
end Cycle
