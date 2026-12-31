import Widen7
namespace Cycle.Seven.Flow

-- One entry in the compiler scratch array. High is needed for reachable
-- scratch ends even if two callers bind different widths.
structure Pack where
  calls : Nat
  bytes : Nat
  high : Nat
  tag : Width

def empty : Pack := ⟨0,0,0,.unused⟩
def single (w : Nat) : Pack := ⟨1,w,w,.fixed w⟩
def joinWidth : Width → Width → Width
  | .unused,b => b
  | .fixed w,b => addWidth b w
  | .mixed,_ => .mixed

def plus (a b : Pack) : Pack :=
  ⟨a.calls+b.calls,a.bytes+b.bytes,max a.high b.high,joinWidth a.tag b.tag⟩

def pack : List Nat → Pack
  | [] => empty
  | w::ws => plus (single w) (pack ws)

theorem tag_eq (ws) : (pack ws).tag = summary ws := by
  induction ws <;> simp_all [pack,empty,summary,plus,single,joinWidth]

theorem fields (ws) : (pack ws).calls = ws.length ∧ (pack ws).bytes = ws.sum ∧
    ∀ b, (pack ws).high ≤ b ↔ ∀ w ∈ ws, w ≤ b := by
  induction ws with
  | nil => simp [pack,empty]
  | cons w ws ih =>
    simp only [pack,plus,single,List.length_cons,List.sum_cons,ih.1,ih.2.1,
      Nat.max_le,List.forall_mem_cons,ih.2.2,Nat.add_comm 1]
    exact ⟨trivial,trivial,fun _ => trivial⟩

theorem width_assoc (b c : Width) (w : Nat) :
    joinWidth (addWidth b w) c = addWidth (joinWidth b c) w := by
  cases b with
  | unused => rfl
  | mixed => rfl
  | fixed a =>
    by_cases e : a = w
    · subst a; cases c <;> simp [joinWidth,addWidth] <;> split <;> simp_all [addWidth]
    · cases c with
      | unused => simp [joinWidth,addWidth,e]
      | mixed => simp [joinWidth,addWidth,e]
      | fixed d => by_cases h : d = a <;> simp [joinWidth,addWidth,h,e]

theorem pack_append (xs ys) : pack (xs++ys) = plus (pack xs) (pack ys) := by
  induction xs with
  | nil => simp [pack,plus,empty,joinWidth]
  | cons a l ih =>
    simp [pack,ih,plus,single,joinWidth,Nat.add_assoc,Nat.max_assoc,width_assoc]
    exact (width_assoc _ _ _).symm

theorem exact_fixed (xs w) :
    (pack xs).tag = .fixed w ↔ xs ≠ [] ∧ ∀ x ∈ xs, x = w := by
  rw [tag_eq]
  constructor
  · intro h
    exact ⟨by intro e; subst xs; contradiction,specialize_width h⟩
  · rintro ⟨_,all⟩
    induction xs with
    | nil => contradiction
    | cons a l ih =>
      have z := all a (by simp)
      by_cases e : l = []
      · simp [summary,e,addWidth,z]
      · simp [summary,ih e (fun x i => all x (by simp [i])),z,addWidth]

theorem exact_unused (xs) : (pack xs).tag = .unused ↔ xs = [] := by
  cases xs with
  | nil => simp [pack,empty]
  | cons a l =>
    rw [tag_eq,summary]
    cases summary l <;> simp [addWidth] <;> split <;> simp

theorem exact_mixed (xs) : (pack xs).tag = .mixed ↔
    ∃ a ∈ xs, ∃ b ∈ xs, a ≠ b := by
  constructor
  · intro h
    cases xs with
    | nil => contradiction
    | cons a l =>
      have i : a ∈ a::l := by simp
      refine ⟨a,i,?_⟩
      apply Classical.byContradiction
      intro f
      have e := (exact_fixed (a::l) a).mpr ⟨by simp,fun x j =>
        Classical.byContradiction fun n => f ⟨x,j,Ne.symm n⟩⟩
      rw [h] at e; contradiction
  · rintro ⟨a,i,b,j,ne⟩
    cases h : (pack xs).tag with
    | mixed => rfl
    | unused => rw [(exact_unused xs).mp h] at i; contradiction
    | fixed w =>
      have k := ((exact_fixed xs w).mp h).2
      exact False.elim (ne ((k a i).trans (k b j).symm))

-- Rebinding replaces the width, it does not add a displacement.
def setWidth (b : Option Nat) (x : Pack) : Pack :=
  match b with
  | none => x
  | some w => if x.calls = 0 then empty else ⟨x.calls,w*x.calls,w,.fixed w⟩

def multiply (n : Nat) (x : Pack) : Pack :=
  if n = 0 then empty else ⟨n*x.calls,n*x.bytes,x.high,x.tag⟩

def bind (b : Option Nat) (xs : List Nat) := xs.map (fun w => b.getD w)
def copiesOf (xs : List Nat) : Nat → List Nat
  | 0 => []
  | n+1 => xs ++ copiesOf xs n

theorem rebound (b xs) : pack (bind b xs) = setWidth b (pack xs) := by
  cases b with
  | none => simp [bind,setWidth]
  | some w =>
    induction xs with
    | nil => simp [bind,setWidth,pack,empty]
    | cons a l ih =>
      change pack (w :: bind (some w) l) = _
      rw [pack,ih]
      cases l <;> simp [pack,setWidth,plus,empty,single,joinWidth,addWidth,Nat.mul_add,
        Nat.add_assoc,Nat.add_comm,Nat.add_left_comm]

theorem idem (x : Width) : joinWidth x x = x := by cases x <;> simp [joinWidth,addWidth]
theorem repeated (xs n) : pack (copiesOf xs n) = multiply n (pack xs) := by
  induction n with
  | zero => simp [copiesOf,multiply,pack]
  | succ n ih =>
    rw [copiesOf,pack_append,ih]
    cases n
    · simp [multiply,plus,empty]
      cases (pack xs).tag <;> simp [joinWidth,addWidth]
    · simp [multiply,plus,idem,Nat.succ_mul,Nat.add_assoc,Nat.add_left_comm,Nat.add_comm,Nat.add_mul]
end Cycle.Seven.Flow
