import Blocks
namespace Cycle.Seven
-- Word addresses use Int so both signs of the stride are representable.
abbrev Data := Int → Nat
def region (s : Int) (w : Nat) (x : Int) := s ≤ x ∧ x < s+w
def move (s d : Int) (w : Nat) (m : Data) : Data :=
  fun x => if d ≤ x ∧ x < d+w then m (s+(x-d)) else m x

theorem exact_union (s : Int) (a b : Nat) (x : Int) :
    region s (a+b) x ↔ region s a x ∨ region (s+a) b x := by
  unfold region; omega

-- Ascending addresses for a left shift. Descending for a right shift.
theorem fuse_left (s d : Int) (a b : Nat) (m : Data) (dir : d ≤ s) :
    move (s+a) (d+a) b (move s d a m) = move s d (a+b) m := by
  funext x
  unfold move
  repeat' split
  all_goals first | rfl | omega | congr 1 <;> omega

theorem fuse_right (s d : Int) (a b : Nat) (m : Data) (dir : s ≤ d) :
    move s d a (move (s+a) (d+a) b m) = move s d (a+b) m := by
  funext x
  unfold move
  repeat' split
  all_goals first | rfl | omega | congr 1 <;> omega

-- Widths are listed low to high. A gap cannot be expressed by this rule.
def chain (s d : Int) : List Nat → Data → Data
  | [],m => m
  | a::l,m =>
    if d ≤ s then chain (s+a) (d+a) l (move s d a m)
    else move s d a (chain (s+a) (d+a) l m)

theorem fusion (s d : Int) (ws : List Nat) (m : Data) :
    chain s d ws m = move s d ws.sum m := by
  induction ws generalizing s d m with
  | nil =>
    funext x
    simp [chain,move]
    split <;> first | rfl | omega
  | cons a l ih =>
    rw [chain,List.sum_cons]
    split
    · rw [ih]; exact fuse_left _ _ _ _ _ (by omega)
    · rw [ih]; exact fuse_right _ _ _ _ _ (by omega)

-- Contextual replacement, quantifying over arbitrary live scratch.
structure Memory where
  data : Data
  scratch : Data
  privateWord : Data

def copyRange (s d : Int) (w : Nat) (m : Memory) :=
  {m with data := move s d w m.data}
def saveRange (s t : Int) (w : Nat) (m : Memory) :=
  {m with scratch := fun x => if t ≤ x ∧ x < t+w then m.data (s+(x-t)) else m.scratch x}
def restoreRange (t d : Int) (w : Nat) (m : Memory) :=
  {m with data := fun x => if d ≤ x ∧ x < d+w then m.scratch (t+(x-d)) else m.data x}

theorem in_context (before after : Memory → Memory) (m : Memory) (s d : Int) (ws) :
    after {(before m) with data := chain s d ws (before m).data} =
      after (copyRange s d ws.sum (before m)) := by rw [fusion]; rfl
end Cycle.Seven
