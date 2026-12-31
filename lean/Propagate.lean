import Demand
namespace Cycle.Seven.Flow
inductive Space where
  | managed
  | scratch (offset : Nat)
  | privateWord
deriving DecidableEq, Repr

inductive Node where
  | skip
  | move (src dst : Space) (binding : Option Nat)
  | seq (a b : Nat)
  | loop (a n : Nat) (binding : Option Nat)
deriving Repr
abbrev Graph7 := Nat → Node
def Earlier (i : Nat) : Node → Prop
  | .seq a b => a < i ∧ b < i
  | .loop a _ _ => a < i
  | _ => True
def Ordered (g : Graph7) (n : Nat) := ∀ i < n, Earlier i (g i)

abbrev ArrayOf (α : Type) := Nat → α
def addAt {α} (add : α → α → α) (f : ArrayOf α) (i : Nat) (x : α) : ArrayOf α :=
  fun j => if j = i then add (f j) x else f j

-- A root list contains (node, bound width). Repeated entries accumulate.
def seed {α} (zero : α) (one : Nat → α) (add : α → α → α) :
    List (Nat × Nat) → ArrayOf α
  | [] => fun _ => zero
  | (i,w)::l => addAt add (seed zero one add l) i (one w)

def push {α} (add : α → α → α) (times : Nat → Option Nat → α → α)
    (r : Node) (x : α) (f : ArrayOf α) : ArrayOf α :=
  match r with
  | .seq a b => addAt add (addAt add f a x) b x
  | .loop a n b => addAt add f a (times n b x)
  | _ => f

def step := push plus (fun n b x => multiply n (setWidth b x))
def expandStep := push (α:=List Nat) (· ++ ·) (fun n b xs => copiesOf (bind b xs) n)
def sweep {α} (send : Node → α → ArrayOf α → ArrayOf α) (g : Graph7) :
    Nat → ArrayOf α → ArrayOf α
  | 0,f => f
  | k+1,f => sweep send g k (send (g k) (f k) f)

def compileFlow (g : Graph7) (n : Nat) (roots : List (Nat × Nat)) :=
  sweep step g n (seed empty single plus roots)
def history (g : Graph7) (n : Nat) (roots : List (Nat × Nat)) :=
  sweep expandStep g n (seed [] (fun w => [w]) (· ++ ·) roots)

theorem update (f : ArrayOf (List Nat)) i xs :
    pack ∘ addAt (· ++ ·) f i xs = addAt plus (pack ∘ f) i (pack xs) := by
  funext j
  by_cases e : j=i <;> simp [addAt,e,pack_append]

theorem inject (l : List (Nat × Nat)) :
    pack ∘ seed [] (fun w => [w]) (· ++ ·) l = seed empty single plus l := by
  induction l with
  | nil => rfl
  | cons a l ih =>
    obtain ⟨i,w⟩ := a
    rw [seed,seed,update,ih]
    have h : pack [w] = single w := by simp [pack,plus,single,empty,joinWidth,addWidth]
    rw [h]

theorem step_exact (r xs f) :
    pack ∘ expandStep r xs f = step r (pack xs) (pack ∘ f) := by
  cases r <;> simp only [step,expandStep,push,update,repeated,rebound]

theorem propagate (g n roots) :
    compileFlow g n roots = pack ∘ history g n roots := by
  suffices ∀ f : ArrayOf (List Nat), sweep step g n (pack ∘ f) = pack ∘ sweep expandStep g n f by
    unfold compileFlow history
    rw [← inject]; exact this _
  clear roots
  induction n with
  | zero => intro; rfl
  | succ k ih =>
    intro f
    rw [sweep,sweep,← ih,step_exact]; rfl

theorem stable {α} (add : α → α → α) tm (g n) (o : Ordered g n)
    (f : ArrayOf α) (j) (h : n ≤ j) :
    sweep (push add tm) g n f j = f j := by
  induction n generalizing f with
  | zero => rfl
  | succ k ih =>
    rw [sweep,ih (fun i hi => o i (by omega)) _ (by omega)]
    have t := o k (by omega)
    cases e : g k <;> rw [e] at t <;> simp only [Earlier] at t <;>
      simp only [push,addAt]
    all_goals repeat' split
    all_goals first | rfl | omega

theorem width_exact (g n roots i) :
    let p := compileFlow g n roots i
    let l := history g n roots i
    (p.tag = .unused ↔ l = []) ∧
    (∀ w, p.tag = .fixed w ↔ l ≠ [] ∧ ∀ x ∈ l, x = w) ∧
    (p.tag = .mixed ↔ ∃ x ∈ l, ∃ y ∈ l, x ≠ y) ∧
    p.calls = l.length ∧ p.bytes = l.sum ∧ (∀ b, p.high ≤ b ↔ ∀ w ∈ l, w ≤ b) := by
  rw [propagate]
  exact ⟨exact_unused _,exact_fixed _,exact_mixed _,fields _⟩
end Cycle.Seven.Flow
