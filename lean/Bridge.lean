import Results
import Scale
namespace Cycle.Plan

-- The physical seed is the first source, even for a signed repeated slice.
theorem seed_head (p x) :
    ∃ e l, expand p x = e::l ∧ e.src = x + seed p := by
  induction p generalizing x with
  | leaf r s d => exact ⟨_,[],rfl,rfl⟩
  | cat a b ia ib =>
    obtain ⟨e,l,t,v⟩ := ia x
    exact ⟨e,l++expand b x,by rw [expand,t]; rfl,v⟩
  | rep a k o t ih =>
    obtain ⟨e,l,t0,v⟩ := ih (x+o)
    refine ⟨e,l++copies (expand a) (x+o+t) t k,?_,?_⟩
    · rw [expand,copies_head,t0]; rfl
    · rw [v,seed]; omega

-- Sorting either initial row gives exactly the same label order.
def key (top : Bool) (m : Move) := if top then m.s else m.d
def ordered (top : Bool) (ms : Input) :=
  ms.mergeSort (fun a b => decide (key top a ≤ key top b))

theorem order_scale {k} (hk : 0 < k) (top ms) :
    ordered top (grow k ms) = grow k (ordered top ms) := by
  unfold ordered grow
  symm
  apply List.map_mergeSort
  intros; cases top <;> simp [key,Move.scale,Nat.mul_le_mul_left_iff hk]

theorem both_rows {k} (hk : 0 < k) (top ms) :
    let whole := fun v => normalize v ++ virtuals (normalize v)
    ordered top (whole (grow k ms)) = grow k (ordered top (whole ms)) := by
  dsimp only
  rw [norm_scale hk,virtual_scale hk,← order_scale hk]
  simp [grow]

-- One node per reference. Scaling changes neither child references nor
-- edge counters. This also covers historical references no longer active.
theorem scaled_ref {k : Nat} {g i p} (h : At g i p) :
    At (fun j => scaleR k (g j)) i (scaleP k p) ∧
    edges (scaleP k p) = edges p ∧
    real (scaleP k p) = real p ∧
    edges (scaleP k p) - real (scaleP k p) = edges p - real p ∧
    ht (scaleP k p) = ht p := by
  obtain ⟨a,b,c,_⟩ := annotations k p
  exact ⟨table_scale _ h,a,b,by rw [a,b],c⟩

-- Exact edge correspondence within each k-fold copy, even at negative strides.
def liftEdge (k : Nat) (j : Int) (e : Edge) :=
  Edge.mk (k*e.src+j) (k*e.dst+j) e.live

theorem expand_scale (k : Nat) (p : Path) (x j : Int) :
    expand (scaleP k p) (k*x+j) = (expand p x).map (liftEdge k j) := by
  induction p generalizing x with
  | leaf r s d =>
    simp only [expand,scaleP,List.map_cons,List.map_nil,liftEdge,Int.mul_add]
    rw [show k*x+j+k*s = k*x+k*s+j by omega,show k*x+j+k*d = k*x+k*d+j by omega]
  | cat a b ia ib => simp [expand,scaleP,ia,ib]
  | rep a n o t ih =>
    have h (m) :
        copies (expand (scaleP k a)) (k*x+j+k*o) (k*t) m =
        (copies (expand a) (x+o) t m).map (liftEdge k j) := by
      induction m with
      | zero => rfl
      | succ m i =>
        simp only [copies,List.map_append,i]
        have eq : k*x+j+k*o+m*(k*t) = k*(x+o+m*t)+j := by
          simp only [Int.mul_add, Int.mul_left_comm (m:Int) (k:Int) t]
          omega
        rw [eq,ih]
    exact h (n+1)

-- The three length tests plus the threshold test are representation
-- independent. Label equality is equality of indices, not of lengths.
theorem guards {k} (hk : 0 < k) (W b H n : Nat) :
    (k*W < k*b ↔ W < b) ∧ (k*W = k*b ↔ W = b) ∧
    (k*b < k*W ↔ b < W) ∧ (k*n ≤ k*H ↔ n ≤ H) :=
  ⟨Nat.mul_lt_mul_left hk,keq hk _ _,Nat.mul_lt_mul_left hk,Nat.mul_le_mul_left_iff hk⟩

end Cycle.Plan
#print axioms Cycle.Plan.expand_scale
