import Widen7
namespace Cycle.Seven.Tile

-- All addresses are in transfer units. The source of a copy is read
-- from the pre-instruction memory (memmove semantics).
structure Copy where
  s : Int
  d : Int
  w : Nat
def dest (a : Copy) := region a.d a.w
def source (a : Copy) := region a.s a.w
def readAt (a : Copy) (x : Int) := a.s+(x-a.d)
def applyList : List Copy → Data → Data
  | [],m => m
  | a::l,m => applyList l (move a.s a.d a.w m)

def Before (a b : Copy) := ∀ x, dest a x → ¬dest b x ∧ ¬source b x

theorem miss (l m x) (h : ∀ a ∈ l, ¬dest a x) : applyList l m x = m x := by
  induction l generalizing m with
  | nil => rfl
  | cons a l ih =>
    rw [applyList,ih _ (fun b i => h b (by simp [i])),move]; split; exact False.elim (h a (by simp) (by assumption)); rfl

theorem hit {l : List Copy} (ok : l.Pairwise Before) (m x) {a : Copy}
    (i : a ∈ l) (j : dest a x) : applyList l m x = m (readAt a x) := by
  induction l generalizing m with
  | nil => contradiction
  | cons b l ih =>
    obtain ⟨ord,t⟩ := List.pairwise_cons.mp ok
    rw [applyList]
    rcases List.mem_cons.mp i with rfl | i
    · rw [miss _ _ _ (fun c u => (ord c u x j).1),move]; split; rfl; contradiction
    · have src : source a (readAt a x) := by unfold dest region at j; unfold source region readAt; omega
      have safe : ¬dest b (readAt a x) := fun z => (ord _ i _ z).2 src
      rw [ih t _ i,move]; split; contradiction; rfl

structure Tile where
  k : Nat
  b : Nat
  w : Nat
  base : Nat → Int
  neg : Bool
  chain : 2 ≤ k
  nonempty : 0 < b
  width : 0 < w

namespace Tile
variable (t : Tile)
def len := t.b*t.w
def stride : Int := if t.neg then -(t.w : Int) else t.w
-- base j is the low address of the entire destination band.
def index (i : Nat) := if t.neg then t.b-1-i else i
def start (j i : Nat) := t.base j + (t.index i*t.w : Nat)
def band (j : Nat) := region (t.base j) t.len
def cell (j i : Nat) := region (t.start j i) t.w
def far := region (if t.neg then t.base 0 - t.w else t.base 0 + t.len) t.w
def Safe := (∀ j < t.k, ∀ l < t.k, j ≠ l → ∀ x, t.band j x → ¬ t.band l x) ∧
  (∀ j < t.k, j ≠ 0 → ∀ x, t.band j x → ¬ t.far x)

def operand (j : Nat) := if j+1 < t.k then t.base (j+1) else t.base 0 + t.stride
def narrow (i j : Nat) : Copy :=
  ⟨t.operand j + (t.index i*t.w : Nat), t.start j i,t.w⟩
def wide (j : Nat) : Copy := ⟨t.operand j,t.base j,t.len⟩

def scalar := (List.range t.b).flatMap (fun i => (List.range t.k).map (t.narrow i))
def middle := ((List.range (t.k-1)).map (fun j => t.wide (j+1)))
def blocked (temp : Int) (m : Memory) : Memory :=
  let r := saveRange (t.base 1) temp t.len m
  restoreRange temp (t.base 0) t.len {r with data := applyList t.middle r.data}

theorem idx {i} (h : i < t.b) : t.index i < t.b := by unfold index; split <;> omega
theorem idx_inv {i} (h : i < t.b) : t.index (t.index i) = i := by
  unfold index; split <;> omega

theorem sub {j i x} (h : i < t.b) (z : t.cell j i x) : t.band j x := by
  have a := Nat.mul_le_mul_right t.w (show t.index i+1 ≤ t.b from t.idx h)
  rw [Nat.succ_mul] at a
  unfold cell region start at z
  unfold band region len
  omega

theorem locate {j x} (z : t.band j x) : ∃ i < t.b, t.cell j i x := by
  unfold band region len at z
  let d := (x-t.base j).toNat
  have e : (d:Int) = x-t.base j := by unfold d; omega
  have hi : d/t.w < t.b := (Nat.div_lt_iff_lt_mul t.width).mpr (by omega)
  refine ⟨_,t.idx hi,?_⟩
  unfold cell region start
  rw [t.idx_inv hi]
  have low := Nat.div_mul_le_self d t.w
  have up := (Nat.div_lt_iff_lt_mul t.width).mp (Nat.lt_succ_self (d/t.w))
  rw [Nat.succ_mul] at up
  omega

theorem unique {i u j x} (hi : i < t.b) (hu : u < t.b)
    (p : t.cell j i x) (q : t.cell j u x) : i = u := by
  have e : t.index i = t.index u := by
    unfold cell region start at p q
    have h (a b : Nat) (lt : a < b) : a*t.w+t.w ≤ b*t.w := by
      rw [← Nat.succ_mul]; exact Nat.mul_le_mul_right _ lt
    by_cases l : t.index i < t.index u
    · have := h _ _ l; omega
    by_cases r : t.index u < t.index i
    · have := h _ _ r; omega
    omega
  exact (t.idx_inv hi).symm.trans ((congrArg t.index e).trans (t.idx_inv hu))

theorem next {i} (hi : i+1 < t.b) (j) :
    t.start j (i+1) = t.start j i + t.stride := by
  unfold start index stride
  split
  · rw [show t.b-1-i = (t.b-1-(i+1))+1 by omega,Nat.succ_mul]; omega
  · rw [Nat.succ_mul]; omega
end Tile
end Cycle.Seven.Tile
