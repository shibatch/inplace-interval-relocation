import Lanes7
namespace Cycle.Seven
-- Bridge between a compressed rank range in the existing RAM semantics
-- and a single MEMMOVE. Expand a unit-width translation in dependency
-- order so that back visits the safe end first.
def adjacent (s d : Int) : Nat → ES
  | 0 => []
  | w+1 =>
    let e : Edge := ⟨s,d,true⟩
    if d ≤ s then adjacent (s+1) (d+1) w ++ [e]
    else e :: adjacent (s+1) (d+1) w

theorem atom (s d : Int) (m : RAM) :
    (put m d (m.data s)).data = move s d 1 m.data := by
  funext x
  by_cases t : x = d
  · simp [move,put,t,show d < d+1 by omega]
  · have h : ¬ (d ≤ x ∧ x < d+1) := by omega
    simp [move,put,t,h]

theorem adjacent_ok (s d : Int) (w : Nat) (m : RAM) :
    (back (adjacent s d w) m).data = move s d w m.data := by
  induction w generalizing s d m with
  | zero =>
    funext x
    simp only [adjacent,back,move]
    split <;> first | rfl | omega
  | succ w ih =>
    rw [adjacent]
    split
    · rename_i dir
      rw [back_append,ih]
      change move _ _ _ (put m d (m.data s)).data = _
      rw [atom,Nat.add_comm w 1]
      exact fuse_left _ _ 1 w _ dir
    · rename_i dir
      simp only [back,store,if_true]
      rw [atom,ih,Nat.add_comm w 1]
      exact fuse_right _ _ 1 w _ (by omega)

theorem replace_block {b x s d w} (ok : implements b x (adjacent s d w)) (m : RAM) :
    (run b x m).mem = {m with data := move s d w m.data} := by
  rw [ok]
  have v := adjacent_ok s d w m
  have t := back_tmp (adjacent s d w) m
  cases a : back (adjacent s d w) m with
  | mk f r =>
    rw [a] at v t
    simp only at v t; rw [v,t]

-- A constant-size summary of all invocations of a shared block.
inductive Width where
  | unused
  | fixed (w : Nat)
  | mixed
def accepts : Width → Nat → Prop
  | .unused,_ => False
  | .fixed w,x => x = w
  | .mixed,_ => True
def addWidth : Width → Nat → Width
  | .unused,x => .fixed x
  | .fixed w,x => if w = x then .fixed w else .mixed
  | .mixed,_ => .mixed
def summary : List Nat → Width
  | [] => .unused
  | x::xs => addWidth (summary xs) x

theorem summarize (xs : List Nat) (x : Nat) (h : x ∈ xs) :
    accepts (summary xs) x := by
  induction xs with
  | nil => contradiction
  | cons a l ih =>
    rw [summary]
    rcases List.mem_cons.mp h with rfl | i
    · cases summary l with
      | unused => rfl
      | mixed => trivial
      | fixed w => rw [addWidth]; split <;> simp_all [accepts]
    · specialize ih i
      cases e : summary l with
      | unused => rw [e] at ih; contradiction
      | mixed => trivial
      | fixed w => rw [e] at ih; rw [addWidth]; split <;> simp_all [accepts]

theorem specialize_width {xs w} (h : summary xs = .fixed w) :
    ∀ x ∈ xs, x = w := by
  intro x i
  have z := summarize xs x i
  rw [h] at z
  exact z
end Cycle.Seven
