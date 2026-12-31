import Rank
namespace Cycle.DFS
-- node, signed lane displacement, local start rank, remaining count
structure Frame where
  c : Cursor
  n : Nat
abbrev Stack := List Frame
def push (c : Cursor) (n : Nat) (tail : Stack) : Stack :=
  if n = 0 then tail else ⟨c,n⟩::tail

-- One microstep returns at most one output. A suspended repeat stores
-- the next rank, so there is no array of pending copies.
def tick (g : Graph) (cnt : Nat → Nat) : Stack → Option Edge × Stack
  | [] => (none,[])
  | ⟨c,n⟩::tail =>
    match next g cnt c with
    | .inl e => (some e,tail)
    | .inr d =>
      let m := min n (cnt d.id - d.r)
      (none,⟨d,m⟩ :: push {c with r := c.r+m} (n-m) tail)

def part (p : Path) (x : Int) (r n : Nat) := ((expand p x).drop r).take n
theorem divide (p x r n m) (h : m ≤ n) :
    part p x r n = part p x r m ++ part p x (r+m) (n-m) := by
  unfold part
  conv => lhs; rw [← Nat.add_sub_of_le h,List.take_add,List.drop_drop]

variable {g : Graph} {cnt : Nat → Nat} {i : Nat} {p : Path}
-- A single descent preserves the complete intersecting portion, even
-- when a repeat starts in the middle of a later copy.
theorem descend (ann : Annotated g cnt) (ref : At g i p) (x : Int) (r : Nat)
    (ok : r < edges p) (d : Cursor) (eq : next g cnt ⟨i,x,r⟩ = .inr d) :
    ∃ a, At g d.id a ∧ ht a < ht p ∧ d.r < edges a ∧
    ∀ m, d.r+m ≤ edges a → r+m ≤ edges p →
      part p x r m = part a d.x d.r m := by
  cases ref with
  | leaf e => simp [next,e] at eq
  | @cat i j l a b e _ _ ha hb =>
    simp only [next,e,ann ha] at eq
    simp only [edges] at ok
    split at eq
    · cases eq
      refine ⟨a,ha,by simp [ht]; omega,by assumption,?_⟩
      intro m h _
      apply List.ext_getElem?
      dsimp only at h
      intro u
      simp only [part,expand,List.getElem?_take,List.getElem?_drop]
      split
      · exact List.getElem?_append_left (by rw [path_length]; omega)
      · rfl
    · cases eq
      refine ⟨b,hb,by simp [ht]; omega,by dsimp; omega,?_⟩
      intro m h _
      apply List.ext_getElem?
      intro u
      simp only [part,expand,List.getElem?_take,List.getElem?_drop]
      rw [List.getElem?_append_right (by rw [path_length]; omega),path_length,
        show r+u-edges a = r-edges a+u by omega]
  | @rep i j a k o t e _ ha =>
    simp only [next,e,ann ha] at eq
    cases eq
    have pos := pos_edges a
    refine ⟨a,ha,by simp [ht],Nat.mod_lt r pos,?_⟩
    intro m h z
    simp only [edges] at z
    dsimp only at h
    apply List.ext_getElem?
    intro u
    simp only [part,expand,List.getElem?_take,List.getElem?_drop]
    split
    · have small : r % edges a + u < edges a := by omega
      have form : r+u = edges a * (r / edges a) + (r % edges a + u) := by
        have := Nat.mod_add_div r (edges a); omega
      rw [copy_index _ _ _ _ _ (by omega), form,Nat.mul_add_div pos,
        Nat.div_eq_of_lt small,Nat.add_zero,Nat.mul_add_mod,Nat.mod_eq_of_lt small]
    · rfl

-- The output and remaining budget are ghost indices, never stored.
inductive Good (g : Graph) (H : Nat) : Stack → List Edge → Nat → Prop where
  | nil : Good g H [] [] 0
  | cons {i p x r n t es b} : At g i p → 0 < n → r+n ≤ edges p →
      t.length + ht p ≤ H → Good g H t es b →
      Good g H (⟨⟨i,x,r⟩,n⟩::t) (part p x r n ++ es) (n * ht p + b)

variable {H b : Nat} {t : Stack} {es : List Edge}

theorem positive (p) : 0 < ht p := by cases p <;> simp [ht] <;> omega
theorem depth (h : Good g H t es b) : t.length ≤ H := by
  cases h with
  | nil => simp
  | @cons i p x r n t es b ref pos ok lim tail =>
    have := positive p
    rw [List.length_cons]; omega

theorem suspend (ref : At g i p) (x : Int) (r n : Nat) (ok : r+n ≤ edges p)
    (lim : t.length + ht p ≤ H) (tail : Good g H t es b) :
    Good g H (push ⟨i,x,r⟩ n t) (part p x r n ++ es) (n * ht p + b) := by
  by_cases e : n = 0
  · simpa [push,e,part] using tail
  · rw [push,if_neg e]; exact .cons ref (by omega) ok lim tail

theorem leaf_edge (ref : At g i p) (x : Int) (r n : Nat) (pos : 0 < n)
    (ok : r+n ≤ edges p) (e : Edge) (eq : next g cnt ⟨i,x,r⟩ = .inl e) :
    part p x r n = [e] := by
  cases ref with
  | leaf h =>
    simp only [edges] at ok
    simp [next,h] at eq
    simp [part,expand,← eq,show r = 0 by omega,show n = 1 by omega]
  | cat h => simp only [next,h] at eq; split at eq <;> contradiction
  | rep h => simp [next,h] at eq

theorem advance (ann : Annotated g cnt) (h : Good g H t es b) (ne : t ≠ []) :
    ∃ es' b', es = (tick g cnt t).1.toList ++ es' ∧ b' < b ∧
      Good g H (tick g cnt t).2 es' b' := by
  cases h with
  | nil => contradiction
  | @cons i p x r n t es b ref pos ok lim tail =>
    simp only [tick]
    cases e : next g cnt ⟨i,x,r⟩ with
    | inl a =>
      have hp := Nat.mul_pos pos (positive p)
      exact ⟨es,b,by rw [leaf_edge ref x r n pos ok a e]; rfl,by omega,tail⟩
    | inr d =>
      obtain ⟨a,ha,lt,room,f⟩ := descend ann ref x r (by omega) d e
      simp only [ann ha]
      let m := min n (edges a - d.r)
      have mp : 0 < m := by unfold m; omega
      have mn : m ≤ n := Nat.min_le_left _ _
      have me : d.r+m ≤ edges a := by unfold m; omega
      have cont := suspend ref x (r+m) (n-m) (by omega) lim tail
      have sp : (push ⟨i,x,r+m⟩ (n-m) t).length + ht a ≤ H := by
        unfold push; split <;> simp only [List.length_cons] at * <;> omega
      refine ⟨part a d.x d.r m ++ (part p x (r+m) (n-m) ++ es),
        m*ht a + ((n-m)*ht p + b),?_,?_,?_⟩
      · rw [divide p x r n m mn,f m me (by omega),List.append_assoc]; rfl
      · have v := Nat.mul_lt_mul_of_pos_left lt mp
        have w := Nat.sub_mul n m (ht p)
        have u := Nat.mul_le_mul_right (ht p) mn
        omega
      · cases d
        exact .cons ha mp me sp cont

-- Trace of the actual lazy iterator. No buffering of the output is
-- required: es only records the sequence observed by the consumer.
inductive Trace (g : Graph) (cnt : Nat → Nat) (H : Nat) :
    Stack → List Edge → Nat → Prop where
  | done : Trace g cnt H [] [] 0
  | step {t es k} : t ≠ [] → t.length ≤ H →
    Trace g cnt H (tick g cnt t).2 es k →
    Trace g cnt H t ((tick g cnt t).1.toList ++ es) (k+1)

theorem finish (ann : Annotated g cnt) (h : Good g H t es b) :
    ∃ k ≤ b, Trace g cnt H t es k := by
  induction b using Nat.strongRecOn generalizing t es with
  | ind b ih =>
    by_cases z : t = []
    · subst t; cases h; exact ⟨0,by omega,.done⟩
    obtain ⟨ys,c,e,lt,u⟩ := advance ann h z
    obtain ⟨k,le,tr⟩ := ih c lt u
    exact ⟨k+1,by omega,e.symm ▸ Trace.step z (depth h) tr⟩

theorem dfs (ann : Annotated g cnt) (ref : At g i p) (x : Int) (r n : Nat)
    (ok : r+n ≤ edges p) :
    ∃ k ≤ n * ht p, Trace g cnt (ht p) (push ⟨i,x,r⟩ n []) (part p x r n) k := by
  simpa using finish ann (suspend ref x r n ok (H:=ht p) (by simp) .nil)
end Cycle.DFS
