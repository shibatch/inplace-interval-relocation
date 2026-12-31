import Rows
import Stores
namespace Cycle

-- Elementary slices of a winner at a fixed lane offset.
def compose (source : Bool) (a b : ES) := if source then a++b else b++a

theorem elementary_edges (s a b w d x) :
    expand (elementary s a b w d) x =
      compose s (expand a x) (expand b (x+((w:Int)-d))) := by
  cases s <;> simp [elementary,joined,compose,expand,copies]

-- Literal successive one-pass updates. The winner retains the same root.
-- For loser j the tail starts at W-u_j-i*B after i complete passes.
def passes (s : Bool) (a : ES) (b : Path) (y B : Int) : Nat → ES
  | 0 => a
  | n+1 => compose s (passes s a b y B n) (expand b (y-n*B))

theorem forward_passes (a b y B n) :
    passes true a b y B n = a ++ copies (expand b) y (-B) n := by
  induction n with
  | zero => simp [passes,copies]
  | succ n ih => simp [passes,compose,copies,ih,Int.mul_neg,Int.sub_eq_add_neg]

theorem backward_passes (a b y B n) :
    passes false a b y B (n+1) =
      copies (expand b) (y-n*B) B (n+1) ++ a := by
  induction n with
  | zero => simp [passes,compose,copies]
  | succ n ih =>
    rw [passes,ih,copies_head _ _ _ (n+1)]
    simp only [compose,Bool.false_eq_true,if_false,List.append_assoc,Int.natCast_succ,
      Int.add_mul,Int.one_mul]
    rw [show y-(n*B+B)+B = y-n*B by omega]

theorem accelerated_edges (s a b k W u B x) :
    expand (phasePath s a b k W u B) x =
      passes s (expand a x) b (x+((W:Int)-u)) B (k+1) := by
  cases s
  · rw [backward_passes]
    simp only [phasePath,joined,Bool.false_eq_true,if_false,expand]
    rw [show x + ((W:Int)-u-k*(B:Int)) = x + ((W:Int)-u)-k*(B:Int) by omega]
  · rw [forward_passes]
    rfl

-- The formula above agrees with the current truncated winner width.
theorem current_slice (W prev d i B : Nat) (x : Int) (fits : i*B+prev+d ≤ W) :
    x + (((W-i*B-prev:Nat):Int) - d) = x+((W:Int)-(prev+d:Nat))-i*(B:Int) := by
  rw [Int.ofNat_sub (by omega : prev ≤ W-i*B), Int.ofNat_sub (by omega : i*B ≤ W)]
  simp only [Int.natCast_add,Int.natCast_mul]
  omega

-- The two rows and their active prefix at the unit level. A block step
-- eliminates a nonempty suffix. Each transition starts from the lists
-- returned by the preceding one, with no invariant as a constructor premise.
inductive Trace (I : ES) : Pieces → Pieces → List Call → Prop where
  | init {S D} : (initial I).Perm S → S.Perm D → starts S = stops D → Trace I S D []
  | splice {l a r b u w cs} :
      Trace I (l++a++r++b) (u++b++w++a) cs →
      a.length = b.length → 0 < a.length →
      Trace I (l++a.zipWith join b++r) (u++a.zipWith join b++w) cs
  | emit {S D a cs label} : Trace I (S++a) (D++a) cs →
      label.map Call.es = a.map Piece.es → 0 < a.length → Trace I S D (label++cs)

variable {I : ES} {S D : Pieces} {cs : List Call}

theorem rows_ok (h : Trace I S D cs) : Rows I S D cs := by
  induction h with
  | init p q r => exact ⟨(Reduce.start.reorder p),q,r⟩
  | splice _ e _ ih => exact (row_contract ih e).1
  | emit _ eq _ ih => exact row_emit ih eq

theorem prefix_ok (h : Trace I S D cs) :
    ∃ original tail, (initial I).Perm original ∧ starts original = starts S ++ tail := by
  induction h with
  | @init A B p _ _ => exact ⟨A,[],p,by simp⟩
  | @splice l a r b u w cs t len _ ih =>
    obtain ⟨init,tail,p,z⟩ := ih
    refine ⟨init,starts b ++ tail,p,?_⟩
    rw [z,(row_contract (rows_ok t) len).2,List.append_assoc]
  | @emit S D a cs label _ _ _ ih =>
    obtain ⟨init,tail,p,z⟩ := ih
    exact ⟨init,starts a ++ tail,p,by rw [z]; simp [starts]⟩

theorem lemma1_rows (v : Valid I) (h : Trace I S D cs) :
    Invariant I S cs ∧
    (starts S ++ insides S ++ srcs (cover cs)).Perm (srcs I) ∧
    (starts S ++ insides S ++ srcs (cover cs)).Nodup ∧
    ∃ original tail, (initial I).Perm original ∧ starts original = starts S ++ tail := by
  obtain ⟨a,b,c⟩ := lemma1 (rows_ok h).steps v.perm v.once
  exact ⟨a,b,c,prefix_ok h⟩

theorem theorem1_rows {g} {ys : Bands g} (v : Valid I) (h : Trace I [] [] (calls ys)) :
    let bs := program ys
    (∀ m, Relocates I m (play bs m).mem ∧ (play bs m).count = volumeOf I) ∧
    (targets (stream bs)).Perm (dsts (I.filter Edge.live)) ∧
    (∀ u, (evalOps (stream bs) u).ram = (play bs u.ram).mem) ∧
    (∀ ws, Sufficient I ws → volumeOf I ≤ ws.length) :=
  theorem1 v (rows_ok h).steps
end Cycle
#print axioms Cycle.lemma1_rows
#print axioms Cycle.accelerated_edges
#print axioms Cycle.theorem1_rows

namespace Cycle

-- The part of the opposite row after the winner. Each strict step
-- takes its rightmost label and inserts it immediately after the winner.
def rotR {α : Type} (xs : List α) := xs.reverse.take 1 ++ xs.dropLast
theorem rot_last {α : Type} (xs : List α) (y : α) :
    rotR (xs++[y]) = y::xs := by
  simp [rotR]

def rotateN {α : Type} (xs : List α) : Nat → List α
  | 0 => xs
  | i+1 => rotR (rotateN xs i)

theorem passes_restore {α : Type} (xs ys : List α) :
    rotateN (xs++ys) ys.length = ys++xs := by
  induction ys generalizing xs with
  | nil => simp [rotateN]
  | cons y ys ih =>
    rw [show xs ++ y::ys = (xs++[y])++ys by simp, List.length_cons, rotateN, ih,
        ← List.append_assoc, rot_last]
    rfl

theorem entire_pass {α : Type} (ys : List α) :
    rotateN ys ys.length = ys := by simpa using passes_restore [] ys

-- The actual unbatched update for a single loser's path as shrinking
-- advances. prev is the total width before this loser in scan order.
def literal (s : Bool) (a b : Path) (W prev d B : Nat) : Nat → Path
  | 0 => a
  | n+1 => elementary s (literal s a b W prev d B n) b (W-n*B-prev) d

theorem literal_passes (s a b W prev d B n x)
    (inside : prev + d ≤ B) (fits : n*B < W) :
    expand (literal s a b W prev d B n) x =
      passes s (expand a x) b (x+((W:Int)-(prev+d:Nat))) B n := by
  induction n with
  | zero => rfl
  | succ n ih =>
    rw [Nat.succ_mul] at fits
    rw [literal,elementary_edges,ih (by omega),current_slice W prev d n B x (by omega),passes]

theorem batched_equals_elementary (s a b k W prev d B x)
    (inside : prev+d ≤ B) (fits : (k+1)*B < W) :
    expand (phasePath s a b k W (prev+d) B) x =
      expand (literal s a b W prev d B (k+1)) x := by
  rw [accelerated_edges,literal_passes _ _ _ _ _ _ _ _ _ inside fits]

end Cycle
#print axioms Cycle.batched_equals_elementary
