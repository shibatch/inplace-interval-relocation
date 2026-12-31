import Replay
namespace Cycle

-- Index-based lookup. Used to relate the arena to proof-level expressions,
-- never charged as a fresh expansion on a replay or on a lane.
def decode (g : Graph) : Nat → Nat → Option Path
  | 0, _ => none
  | n+1, i =>
    match g i with
    | .leaf r s d => some (.leaf r s d)
    | .cat j k => do
      let a ← decode g n j
      let b ← decode g n k
      pure (.cat a b)
    | .rep j k o t => do
      let a ← decode g n j
      pure (.rep a k o t)

variable {g : Graph}
theorem decode_ref {i p} (a : At g i p) (n : Nat) (h : i < n) :
    decode g n i = some p := by
  induction a generalizing n with
  | leaf e => cases n with
    | zero => omega
    | succ => simp [decode, e]
  | cat e l r _ _ ia ib => cases n with
    | zero => omega
    | succ m => simp [decode, e, ia m (by omega), ib m (by omega)]
  | rep e l _ ia => cases n with
    | zero => omega
    | succ m => simp [decode, e, ia m (by omega)]

theorem unique_view {i a b} (x : At g i a) (y : At g i b) : a = b := by
  have u := decode_ref x (i+1) (by omega)
  have v := decode_ref y (i+1) (by omega)
  rw [u] at v
  exact Option.some.inj v

-- Compile directly from the referenced row semantics.
def fromId (x : Band g) :=
  match decode g (x.id+1) x.id with
  | none => Code.skip
  | some p => Code.loop x.width 0 1 (lane p)

def play : List Code → RAM → Result
  | [], m => ⟨m,1,0,0⟩
  | a::as, m => followed (run a 0 m) (play as)

theorem arena_replay (xs : Bands g) :
    play (xs.map fromId) = execute xs := by
  induction xs with
  | nil => rfl
  | cons x xs ih =>
    have ref := decode_ref x.ref (x.id+1) (by omega)
    funext m
    simp only [List.map_cons, play, fromId, ref, execute, group, ih]

-- The main statement for a precompiled list of group programs.
theorem lemma3_arena {V : Nat} {ys : Bands g} (h : History g V [] ys) (m : RAM) :
    let program := ys.map fromId
    let r := play program m
    r.count = V ∧
    (V = 0 → r.ticks = 1) ∧
    (0 < V → V ≤ r.ticks ∧ r.ticks + mass seek ys ≤ 67*V) ∧
    r.high ≤ 5 * depth ys := by
  dsimp only
  rw [arena_replay]
  exact verified_cycle h m

-- Arithmetic bridge for a batched pass. u is the sum of widths *before*
-- the current loser, d its width. Each winner reference remains live.
theorem phase_width {W B q u d : Nat}
    (pass : q*B < W) (inside : u+d ≤ B) :
    W - q*u = (W - q*(u+d)) + q*d ∧ 0 < W - q*(u+d) := by
  have x := Nat.mul_le_mul_left q inside
  rw [Nat.mul_add] at x ⊢
  omega

theorem phase_quotient {W B : Nat} (pos : 0 < B) (fits : B < W) :
    let q := (W-1)/B
    0 < q ∧ q * B < W := by
  dsimp only
  have t := Nat.div_mul_le_self (W-1) B
  have u := Nat.div_pos (show B ≤ W-1 by omega) pos
  omega
end Cycle
#print axioms Cycle.lemma3_arena
