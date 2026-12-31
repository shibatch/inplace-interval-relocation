import Arena
namespace Cycle
structure Edge where
  src : Int
  dst : Int
  live : Bool
deriving DecidableEq, Repr
abbrev ES := List Edge
def srcs (es : ES) := es.map Edge.src
def dsts (es : ES) := es.map Edge.dst

def Walk : Int → ES → Int → Prop
  | s, [], d => s = d
  | s, e::es, d => s = e.src ∧ Walk e.dst es d

theorem walk_append {s t : Int} {a b : ES} :
    Walk s (a ++ b) t ↔ ∃ u, Walk s a u ∧ Walk u b t := by
  induction a generalizing s with
  | nil => simp [Walk]
  | cons e a ih =>
    simp only [List.cons_append, Walk, ih]
    exact ⟨fun ⟨h,u,p,q⟩ => ⟨u,⟨h,p⟩,q⟩, fun ⟨u,⟨h,p⟩,q⟩ => ⟨h,u,p,q⟩⟩

def closed (es : ES) := ∃ s, Walk s es s

theorem rotate {a b : ES} (h : closed (a++b)) : closed (b++a) := by
  obtain ⟨s,q⟩ := h
  obtain ⟨u,p,r⟩ := walk_append.mp q
  exact ⟨u,walk_append.mpr ⟨s,r,p⟩⟩

theorem ends {s d es} (w : Walk s es d) :
    (s :: dsts es).Perm (d :: srcs es) := by
  induction es generalizing s with
  | nil => simp [Walk] at w; simp [w,srcs,dsts]
  | cons e es ih =>
    obtain ⟨rfl,h⟩ := w
    exact ((ih h).cons e.src).trans (List.Perm.swap _ _ _)

theorem closed_perm {es} (h : closed es) : (dsts es).Perm (srcs es) := by
  obtain ⟨_,w⟩ := h
  exact (ends w).cons_inv

theorem disjoint_parts {α} {a b : List α} (h : (a++b).Nodup) :
    a.Nodup ∧ b.Nodup ∧ ∀ x ∈ a, x ∉ b := by
  obtain ⟨p,q,r⟩ := List.pairwise_append.mp h
  exact ⟨p,q,fun x i j => r x i x j rfl⟩

-- A path denotes a forward sequence, each repeat displaced by o+j*t.
def copies (f : Int → ES) (x t : Int) : Nat → ES
  | 0 => []
  | n+1 => copies f x t n ++ f (x + n*t)

def expand : Path → Int → ES
  | .leaf r s d, x => [⟨x+s,x+d,r⟩]
  | .cat a b, x => expand a x ++ expand b x
  | .rep a k o t, x => copies (expand a) (x+o) t (k+1)

theorem copies_head (f : Int → ES) (x t : Int) (n : Nat) :
    copies f x t (n+1) = f x ++ copies f (x+t) t n := by
  induction n with
  | zero => simp [copies]
  | succ n ih =>
    rw [copies, ih, List.append_assoc, copies]
    simp only [Int.natCast_succ, Int.add_mul, Int.one_mul]
    rw [show x + (n*t + t) = x+t+n*t by omega]

theorem nonempty_path (p : Path) (x) : expand p x ≠ [] := by
  induction p generalizing x with
  | leaf => simp [expand]
  | cat a b ia ib => simp [expand, ia]
  | rep a k o t ih => simp [expand, copies, ih]

structure Call where
  path : Path
  base : Int

def Call.es (c : Call) := expand c.path c.base
def cover (cs : List Call) := (cs.map Call.es).flatten

def units (f : Int → ES) (x : Int) : Nat → ES
  | 0 => []
  | n+1 => f x ++ units f (x+1) n

def callsAt (p : Path) (x : Int) : Nat → List Call
  | 0 => []
  | n+1 => ⟨p,x⟩ :: callsAt p (x+1) n

variable {g : Graph}
def calls : Bands g → List Call
  | [] => []
  | b :: bs => callsAt b.p 0 b.width ++ calls bs

end Cycle
