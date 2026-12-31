import Acceleration
import Rank

/- Cost and scaling semantics of one maximal strict phase. The scanning
   list is in loser order. Each winner/loser Path is an existing reference.
   Step costs count new rows, not nodes of the unfolded paths. -/
namespace Cycle.Plan
structure Label where
  w : Nat
  p : Path

abbrev RowList := List Label
def lengths (xs : RowList) := xs.map Label.w
def prod : RowList → Nat
  | [] => 1
  | a :: l => a.w * prod l
def span : RowList → Nat
  | [] => 0
  | a :: l => a.w + span l
def ok (L : Nat) (xs : RowList) := ∀ x ∈ xs, 0 < x.w ∧ x.w ≤ L
def bounded (h : Nat) (xs : RowList) := ∀ x ∈ xs, ht x.p ≤ h

theorem prod_app (xs ys) : prod (xs++ys) = prod xs * prod ys := by
  induction xs with
  | nil => simp [prod]
  | cons x xs ih => simp [prod,ih,Nat.mul_assoc]
theorem prod_perm {xs ys} (p : xs.Perm ys) : prod xs = prod ys := by
  induction p with
  | nil => rfl
  | cons _ _ ih => simp [prod,ih]
  | swap => simp [prod,Nat.mul_left_comm]
  | trans _ _ i j => exact i.trans j

def quotient (W B : Nat) := (W-1)/B
def rem (W B : Nat) := W - quotient W B * B
-- A partial pass visits the longest initial sequence fitting strictly.
def residual : Nat → RowList → Nat
  | w, [] => w
  | w, a::l => if a.w < w then residual (w-a.w) l else w

def left (W : Nat) (ls : RowList) := residual (rem W (span ls)) ls

theorem resid_bounds (w l) (p : 0 < w) : 0 < residual w l ∧ residual w l ≤ w := by
  induction l generalizing w with
  | nil => exact ⟨p,Nat.le_refl _⟩
  | cons a l ih =>
    rw [residual]
    split
    · have := ih (w-a.w) (by omega); omega
    · omega

-- The previous winner becomes the first loser of a new strict phase.
theorem first_loss (W a l) (p : a.w < W) :
    0 < left W (a::l) ∧ left W (a::l) + a.w ≤ W := by
  have r := Nat.div_mul_le_self (W-1) (span (a::l))
  change quotient W (span (a::l)) * span (a::l) ≤ W-1 at r
  have b := resid_bounds (rem W (span (a::l))) (a::l) (by unfold rem; omega)
  unfold left
  refine ⟨b.1,?_⟩
  by_cases z : quotient W (span (a::l)) = 0
  · simp only [rem,z,Nat.zero_mul,Nat.sub_zero,residual,p,if_true]
    have := resid_bounds (W-a.w) l (by omega)
    omega
  · have t := Nat.mul_le_mul_right (span (a::l))
      (show 1 ≤ quotient W (span (a::l)) by omega)
    rw [Nat.one_mul] at t
    have d : a.w ≤ span (a::l) := by simp [span]
    unfold rem at b
    unfold rem
    omega

-- The complete batch is optional. One further elementary update is
-- performed exactly for those cumulative endpoints below the residual.
def first (s : Bool) (winner : Label) (a : Path) (q B u : Nat) : Path :=
  match q with
  | 0 => a
  | k+1 => phasePath s a winner.p k winner.w u B

def edit (s : Bool) (w a : Label) (B prev : Nat) : Label :=
  let f := first s w a.p (quotient w.w B) B (prev+a.w)
  if prev+a.w < rem w.w B then
    ⟨a.w,elementary s f w.p (rem w.w B - prev) a.w⟩
  else ⟨a.w,f⟩

def editAll (s : Bool) (w : Label) (B : Nat) : Nat → RowList → RowList
  | _, [] => []
  | u, a::l => edit s w a B u :: editAll s w B (u+a.w) l

def fresh (W B : Nat) : Nat → RowList → Nat
  | _, [] => 0
  | u, a::l => ((if quotient W B = 0 then 0 else 2) +
      (if u+a.w < rem W B then 2 else 0)) + fresh W B (u+a.w) l

theorem fresh_bounds (W a l) (d : a.w < W) :
    2 ≤ fresh W (span (a::l)) 0 (a::l) ∧
    fresh W (span (a::l)) 0 (a::l) ≤ 4*(a::l).length := by
  constructor
  · rw [fresh]
    split
    · rename_i z
      simp only [rem,z,Nat.zero_mul,Nat.sub_zero,Nat.zero_add,d,if_true]; omega
    · omega
  · suffices ∀ (xs : RowList) (u B : Nat), fresh W B u xs ≤ 4*xs.length from this _ _ _
    intro xs
    induction xs with
    | nil => simp [fresh]
    | cons b xs ih =>
      intro u B
      specialize ih (u+b.w) B
      rw [fresh,List.length_cons]
      split <;> split <;> omega

theorem edit_width (s w a B u) : (edit s w a B u).w = a.w := by
  unfold edit; dsimp only; split <;> rfl

theorem joined_ht (s a b k o t h) (ha : ht a ≤ h) (hb : ht b ≤ h) :
    ht (joined s a b k o t) ≤ h+2 := by
  cases s <;> simp [joined,ht] <;> omega

theorem edit_ht (s w a B u h) (hw : ht w.p ≤ h) (ha : ht a.p ≤ h) :
    ht (edit s w a B u).p ≤ h+4 := by
  have f (n) : ht (first s w a.p n B (u+a.w)) ≤ h+2 := by
    cases n with
    | zero => simp only [first]; omega
    | succ k =>
      cases s <;> simp only [first,phasePath,if_true,Bool.false_eq_true,if_false] <;>
        exact joined_ht _ _ _ _ _ _ _ ha hw
  unfold edit
  dsimp only
  split
  · exact joined_ht _ _ _ _ _ _ (h+2) (f _) (by omega)
  · have := f (quotient w.w B); dsimp only; omega

theorem edit_facts (s w B u xs L h) (hw : ht w.p ≤ h) (a : ok L xs) (b : bounded h xs) :
    let ys := editAll s w B u xs
    ys.length = xs.length ∧ prod ys = prod xs ∧ ok L ys ∧ bounded (h+4) ys := by
  induction xs generalizing u with
  | nil => simp [editAll,prod,ok,bounded]
  | cons x xs ih =>
    simp only [ok,bounded,List.forall_mem_cons] at a b
    obtain ⟨ll,pp,oo,bb⟩ := ih (u+x.w) a.2 b.2
    simp only [editAll,List.length_cons,prod,edit_width,ll,pp,ok,bounded,List.forall_mem_cons]
    exact ⟨trivial,trivial,⟨a.1,oo⟩,edit_ht _ _ _ _ _ _ hw b.1,bb⟩
end Cycle.Plan
