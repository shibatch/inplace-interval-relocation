import Edges
namespace Cycle
theorem pos_edges (p) : 0 < edges p := by
  induction p with
  | leaf => exact Nat.zero_lt_one
  | cat a b ia ib => simp only [edges]; omega
  | rep a k o t ia => exact Nat.mul_pos (by omega : 0 < k+1) ia

theorem copy_length (a x t n) :
    (copies (expand a) x t n).length = n * edges a := by
  have len (p y) : (expand p y).length = edges p := by
    induction p generalizing y with
    | leaf => rfl
    | cat a b ia ib => simp [expand,edges,ia,ib]
    | rep b k o s ih =>
      have q (j) : (copies (expand b) (y+o) s j).length = j * edges b := by
        induction j with
        | zero => simp [copies]
        | succ j i => rw [copies,List.length_append,i,ih,Nat.succ_mul]
      exact q (k+1)
  induction n with
  | zero => simp [copies]
  | succ n i => rw [copies,List.length_append,i,len,Nat.succ_mul]

theorem path_length (p x) : (expand p x).length = edges p := by
  simpa [copies] using copy_length p x 0 1

theorem copy_index (a x t n r) (ok : r < n * edges a) :
    (copies (expand a) x t n)[r]? =
    (expand a (x+((r / edges a : Nat):Int)*t))[r % edges a]? := by
  induction n with
  | zero => simp at ok
  | succ n ih =>
    rw [copies]
    by_cases h : r < n * edges a
    · rw [List.getElem?_append_left (by rwa [copy_length])]
      exact ih h
    · have j := Nat.div_eq_of_lt_le (Nat.le_of_not_lt h) ok
      have d := Nat.mod_add_div r (edges a)
      rw [j,Nat.mul_comm (edges a)] at d
      rw [List.getElem?_append_right (by rw [copy_length]; omega),copy_length,j,
        show r - n*edges a = r % edges a by omega]

-- Query consumes two constant-time tables, not an unfolded Path.
-- The size table is stored once with the DAG during construction.
structure Cursor where
  id : Nat
  x : Int
  r : Nat

def next (g : Graph) (cnt : Nat → Nat) (q : Cursor) : Edge ⊕ Cursor :=
  match g q.id with
  | .leaf b s d => .inl ⟨q.x+s,q.x+d,b⟩
  | .cat i j =>
    if q.r < cnt i then .inr ⟨i,q.x,q.r⟩ else .inr ⟨j,q.x,q.r-cnt i⟩
  | .rep i _ o t => .inr ⟨i,q.x+o+((q.r / cnt i : Nat):Int)*t,q.r % cnt i⟩

-- Tail transition: only the new cursor survives. Fuel bounds steps.
def query (g : Graph) (cnt : Nat → Nat) : Nat → Cursor → Option Edge
  | 0, _ => none
  | n+1, q => match next g cnt q with
    | .inl e => some e
    | .inr q' => query g cnt n q'

variable {g : Graph} {cnt : Nat → Nat} {i n r : Nat} {p : Path}
def Annotated (g : Graph) (cnt : Nat → Nat) :=
  ∀ {i p}, At g i p → cnt i = edges p

-- Existence of the annotation, not a suggested lookup implementation.
theorem counts_exist (g : Graph) : ∃ c, Annotated g c := by
  refine ⟨fun j => ((decode g (j+1) j).map edges).getD 0, ?_⟩
  intro j a h
  simp [decode_ref h (j+1) (by omega)]

theorem rank_exact (ann : Annotated g cnt) (ref : At g i p) (x : Int)
    (ok : r < edges p) (fuel : ht p ≤ n) :
    query g cnt n ⟨i,x,r⟩ = (expand p x)[r]? := by
  induction ref generalizing n r x with
  | leaf e =>
    cases n with
    | zero => simp [ht] at fuel
    | succ n =>
      have : r = 0 := by simp [edges] at ok; omega
      simp [query,next,e,this,expand]
  | @cat i j l a b e _ _ ha hb ia ib =>
    simp only [ht] at fuel
    simp only [edges] at ok
    cases n with
    | zero => omega
    | succ n =>
      simp only [query,next,e,ann ha,expand]
      by_cases z : r < edges a
      · rw [if_pos z,List.getElem?_append_left (by rwa [path_length])]
        exact ia x z (by omega)
      · rw [if_neg z,List.getElem?_append_right (by rw [path_length]; omega),path_length]
        exact ib x (by omega) (by omega)
  | @rep i j a k o t e _ ha ia =>
    simp only [ht] at fuel
    cases n with
    | zero => omega
    | succ n =>
      simp only [query,next,e,ann ha,expand]
      rw [copy_index _ _ _ _ _ ok]
      exact ia _ (Nat.mod_lt _ (pos_edges a)) (by omega)

-- Lazy range: a bounded producer state, no allocation proportional to
-- preceding edges. Asking for the next result just updates the cursor.
structure Window where
  root : Nat
  offset : Int
  rank : Nat
  remaining : Nat
  budget : Nat

def pullWindow (g : Graph) (cnt : Nat → Nat) (w : Window) : Option (Option Edge × Window) :=
  match w.remaining with
  | 0 => none
  | s+1 => some (query g cnt w.budget ⟨w.root,w.offset,w.rank⟩,
                  {w with rank := w.rank+1, remaining := s})

theorem next_window (ann : Annotated g cnt) (ref : At g i p) (x : Int)
    (s : Nat) (ok : r + (s+1) ≤ edges p) (fuel : ht p ≤ n) :
    pullWindow g cnt ⟨i,x,r,s+1,n⟩ =
      some (some ((expand p x)[r]'(by rw [path_length]; omega)), ⟨i,x,r+1,s,n⟩) ∧
    r+1+s ≤ edges p := by
  simp only [pullWindow,rank_exact ann ref x (show r < edges p by omega) fuel,
    List.getElem?_eq_getElem (show r < (expand p x).length by rw [path_length]; omega)]
  exact ⟨trivial,by omega⟩
end Cycle
#print axioms Cycle.rank_exact
#print axioms Cycle.next_window
