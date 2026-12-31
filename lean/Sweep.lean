import Bounds
namespace Cycle.Plan
structure Move where
  s : Nat
  d : Nat
  w : Nat
def Move.scale (k : Nat) (m : Move) := Move.mk (k*m.s) (k*m.d) (k*m.w)
abbrev Input := List Move

def normOrder (ms : Input) := ms.mergeSort (fun a b => decide (a.s ≤ b.s))
def fuse : Input → Input
  | [] => []
  | a::l =>
    match fuse l with
    | [] => [a]
    | b::bs => if a.s+a.w = b.s ∧ a.d+a.w = b.d then
                 {a with w := a.w+b.w} :: bs else a::b::bs

def normalize (ms : Input) :=
  fuse (normOrder (ms.filter (fun a => decide (a.s ≠ a.d))))

def endpoints : Input → List Nat
  | [] => []
  | a::l => a.s::a.d::(a.s+a.w)::(a.d+a.w)::endpoints l
def sorted (ms : Input) :=
  (endpoints ms).mergeSort (fun a b => decide (a ≤ b))

structure Span where
  atPos : Nat
  len : Nat

def covers (ms : Input) (src : Bool) (x y : Nat) :=
  ms.any fun a =>
    let z := if src then a.s else a.d
    decide (z ≤ x ∧ y ≤ z+a.w)

-- Slices delimited by the sorted endpoints. Zero-width cells are skipped.
-- true selects source-only; false selects destination-only.
def cells (ms : Input) (src : Bool) : List Nat → List Span
  | x::y::xs =>
    if x < y ∧ covers ms src x y = true ∧ covers ms (!src) x y = false then
      ⟨x,y-x⟩ :: cells ms src (y::xs)
    else cells ms src (y::xs)
  | _ => []

-- A matching step consumes at least one interval. Fuel = total list length.
def pair : Nat → List Span → List Span → Input
  | n+1, a::as, b::bs =>
    if a.len < b.len then
      ⟨a.atPos,b.atPos,a.len⟩ ::
        pair n as (⟨b.atPos+a.len,b.len-a.len⟩::bs)
    else if b.len < a.len then
      ⟨a.atPos,b.atPos,b.len⟩ ::
        pair n (⟨a.atPos+b.len,a.len-b.len⟩::as) bs
    else ⟨a.atPos,b.atPos,a.len⟩ :: pair n as bs
  | _, _, _ => []

def virtuals (ms : Input) :=
  let e := sorted ms
  pair e.length (cells ms false e) (cells ms true e)
def asLeaf (r : Bool) (a : Move) : Label := ⟨a.w,.leaf r a.s a.d⟩
def initLabels (ms : Input) :=
  ms.map (asLeaf true) ++ (virtuals ms).map (asLeaf false)
def validWidths (L : Nat) (ms : Input) := ∀ a ∈ ms, 0 < a.w ∧ a.w ≤ L
def short (L : Nat) (xs : List Span) := ∀ a ∈ xs, 0 < a.len ∧ a.len ≤ L

theorem norm_length (ms) : (normalize ms).length ≤ ms.length := by
  have t (l : Input) : (fuse l).length ≤ l.length := by
    induction l with
    | nil => simp [fuse]
    | cons a l ih =>
      rw [fuse]
      cases h : fuse l with
      | nil => simp
      | cons b bs =>
        rw [h,List.length_cons] at ih
        simp only [List.length_cons]; split <;> simp <;> omega
  unfold normalize normOrder
  apply Nat.le_trans (t _)
  rw [(List.mergeSort_perm _ _).length_eq]
  exact List.length_filter_le _ _

theorem end_length (ms) : (sorted ms).length = 4*ms.length := by
  unfold sorted; rw [(List.mergeSort_perm _ _).length_eq]
  induction ms with
  | nil => rfl
  | cons a l ih => simp only [endpoints,List.length_cons]; omega

theorem cells_count (ms e) :
    (cells ms false e).length + (cells ms true e).length ≤ e.length := by
  induction e with
  | nil => simp [cells]
  | cons x xs ih =>
    cases xs with
    | nil => simp [cells]
    | cons y ys =>
      simp only [cells]
      simp only [Bool.not_false,Bool.not_true]
      by_cases z : x < y <;> cases a : covers ms false x y <;> cases b : covers ms true x y <;> simp [z,a,b] <;> simp only [List.length_cons] at ih <;> omega

theorem cells_ok {L ms} (h : validWidths L ms) (s e) : short L (cells ms s e) := by
  induction e with
  | nil => simp [cells,short]
  | cons x xs ih =>
    cases xs with
    | nil => simp [cells,short]
    | cons y ys =>
      rw [cells]; split
      · rename_i a
        have p := a.2.1
        simp only [covers,List.any_eq_true,decide_eq_true_eq] at p
        obtain ⟨m,i,b,c⟩ := p
        have z := h m i
        simp only [short,List.forall_mem_cons]
        exact ⟨by omega,ih⟩
      · exact ih

theorem pair_ok {L as bs} (p : short L as) (q : short L bs) (n) :
    validWidths L (pair n as bs) ∧ (pair n as bs).length ≤ n := by
  induction n generalizing as bs with
  | zero => simp [pair,validWidths]
  | succ n ih =>
    cases as with
    | nil => simp [pair,validWidths]
    | cons a as =>
      cases bs with
      | nil => simp [pair,validWidths]
      | cons b bs =>
        simp only [short,List.forall_mem_cons] at p q
        rw [pair]
        split
        · obtain ⟨v,t⟩ := ih p.2 (bs:=⟨b.atPos+a.len,b.len-a.len⟩::bs)
            (by simp only [short,List.forall_mem_cons]; exact ⟨by omega,q.2⟩)
          simp only [validWidths,List.forall_mem_cons,List.length_cons]
          exact ⟨⟨p.1,v⟩,by omega⟩
        · split
          · obtain ⟨v,t⟩ := ih (as:=⟨a.atPos+b.len,a.len-b.len⟩::as)
              (by simp only [short,List.forall_mem_cons]; exact ⟨by omega,p.2⟩) q.2
            simp only [validWidths,List.forall_mem_cons,List.length_cons]
            exact ⟨⟨q.1,v⟩,by omega⟩
          · obtain ⟨v,t⟩ := ih p.2 q.2
            simp only [validWidths,List.forall_mem_cons,List.length_cons]
            exact ⟨⟨p.1,v⟩,by omega⟩

theorem completion {L ms} (h : validWidths L ms) :
    ok L (initLabels ms) ∧ bounded 1 (initLabels ms) ∧
    (initLabels ms).length ≤ 5 * ms.length := by
  obtain ⟨v,t⟩ := pair_ok (cells_ok h false (sorted ms)) (cells_ok h true (sorted ms))
    (sorted ms).length
  change validWidths L (virtuals ms) at v
  change (virtuals ms).length ≤ _ at t
  rw [end_length] at t
  simp only [initLabels,ok,bounded,List.forall_mem_append,List.forall_mem_map,
    asLeaf,ht,List.length_append,List.length_map]
  exact ⟨⟨h,v⟩,by simp,by omega⟩
end Cycle.Plan
