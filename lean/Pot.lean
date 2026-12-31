import Phase
namespace Cycle.Plan

def bits (L : Nat) := L.log2 + 1
def cap (L : Nat) := 2 ^ bits L
theorem cap_pos (L) : 0 < cap L := Nat.pow_pos (by decide)
theorem cap_ge (L) : L ≤ cap L := by
  by_cases z : L = 0
  · omega
  exact Nat.le_of_lt ((Nat.log2_lt z).mp (by unfold bits; omega))

theorem prod_limits {L xs} (h : ok L xs) :
    0 < prod xs ∧ prod xs ≤ cap L ^ xs.length := by
  induction xs with
  | nil => simp [prod]
  | cons x xs ih =>
    obtain ⟨a,b⟩ := (show (0 < x.w ∧ x.w ≤ L) ∧ ok L xs by simpa [ok] using h)
    obtain ⟨i,j⟩ := ih b
    rw [prod,List.length_cons,Nat.pow_succ,Nat.mul_comm]
    exact ⟨Nat.mul_pos i a.1,Nat.mul_le_mul j (Nat.le_trans a.2 (cap_ge _))⟩

-- q is the width of the previous winner, or one at a chain boundary.
-- Every strict phase at least doubles the inverse adjusted potential.
theorem shrink {q r W : Nat} (g : q+r ≤ W) :
    2 * q * r ≤ W * W := by
  have a := Nat.mul_le_mul g g
  rw [Nat.add_mul,Nat.mul_add,Nat.mul_add,Nat.mul_comm r q] at a
  rw [Nat.mul_assoc]; omega

def Potential (L M d s q P : Nat) :=
  2^s * (P*P) ≤ cap L ^ (2*M+d) * q

theorem pot_init {xs L} (h : ok L xs) : Potential L xs.length 0 0 1 (prod xs) := by
  have a := (prod_limits h).2
  unfold Potential
  rw [Nat.pow_zero,Nat.one_mul,Nat.add_zero,Nat.mul_one,Nat.two_mul,Nat.pow_add]
  exact Nat.mul_le_mul a a

theorem pot_phase {L M d s q r W X}
    (h : Potential L M d s q (W*X)) (pos : 0 < W) (loss : q+r ≤ W) :
    Potential L M d (s+1) r (r*X) := by
  unfold Potential at *
  apply Nat.le_of_mul_le_mul_right _ (Nat.mul_pos pos pos)
  rw [Nat.pow_succ]
  calc
    _ = (2^s * (W*X*(W*X))) * (2*r*r) := by ac_rfl
    _ ≤ (cap L ^ (2*M+d) * q) * (2*r*r) := Nat.mul_le_mul_right _ h
    _ = (cap L ^ (2*M+d) * r) * (2*q*r) := by ac_rfl
    _ ≤ _ := Nat.mul_le_mul_left _ (shrink loss)

theorem pot_drop {L M d s q P Q} (h : Potential L M d s q P)
    (le : Q ≤ P) (qq : q ≤ cap L) : Potential L M (d+1) s 1 Q := by
  unfold Potential at *
  rw [← Nat.add_assoc,Nat.pow_succ,Nat.mul_one]
  exact Nat.le_trans (Nat.mul_le_mul_left _ (Nat.mul_le_mul le le))
    (Nat.le_trans h (Nat.mul_le_mul_left _ qq))

theorem phase_count {L M d s q P} (h : Potential L M d s q P)
    (pos : 0 < P) (qq : q ≤ cap L ^ M) (dd : d ≤ M) :
    s ≤ 4 * M * bits L := by
  have z : 2^s ≤ cap L ^ (4*M) := by
    calc
      _ ≤ 2^s * (P*P) := Nat.le_mul_of_pos_right _ (Nat.mul_pos pos pos)
      _ ≤ _ := h
      _ ≤ cap L ^ (2*M+d) * cap L ^ M := Nat.mul_le_mul_left _ qq
      _ = cap L ^ (2*M+d+M) := (Nat.pow_add _ _ _).symm
      _ ≤ _ := Nat.pow_le_pow_right (cap_pos _) (by omega)
  unfold cap at z
  rw [← Nat.pow_mul,Nat.mul_comm (bits L)] at z
  exact (Nat.pow_le_pow_iff_right (by decide : 1 < 2)).mp z
end Cycle.Plan
