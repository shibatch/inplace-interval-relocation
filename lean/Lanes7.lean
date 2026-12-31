import Image7
namespace Cycle.Seven

-- A full class is a counted loop, the tail is a single optional call.
structure Layout where
  repetitions : Nat
  width : Nat
  tail : Nat
def layout (w b : Nat) : Layout := ⟨w/b,b,w%b⟩

def widths (l : Layout) :=
  List.replicate l.repetitions l.width ++ if l.tail = 0 then [] else [l.tail]

theorem coverage (w b : Nat) (pos : 0 < b) :
    (widths (layout w b)).sum = w ∧
    (∀ x ∈ widths (layout w b), 0 < x ∧ x ≤ b) := by
  have sum (n : Nat) : (List.replicate n b).sum = b*n := by
    induction n with
    | zero => simp
    | succ n ih => rw [List.replicate_succ,List.sum_cons,ih,Nat.mul_succ,Nat.add_comm]
  have e := Nat.div_add_mod w b
  have lt := Nat.mod_lt w pos
  have app (l r : List Nat) : (l++r).sum = l.sum+r.sum := by
    induction l <;> simp_all [Nat.add_assoc]
  simp only [widths,layout,app,sum,List.mem_append,List.mem_replicate]
  split <;> simp only [List.sum_nil,List.sum_cons,List.mem_nil_iff,List.mem_cons] <;> constructor <;> intros <;> try omega
  all_goals rename_i hx; rcases hx with ⟨_,rfl⟩|h <;> simp_all
  omega

-- Compact driver instructions. Only one loop class and one tail class
-- for any width. Their semantic expansion is never stored in the image.
inductive Driver where
  | full (n stride : Nat)
  | tail (base width : Nat)
def driver (l : Layout) : List Driver :=
  [.full l.repetitions l.width] ++
    if l.tail = 0 then [] else [.tail (l.repetitions*l.width) l.tail]

def instantiate (a : Image) (d : Desc a.graph) (last : Bool) (x : Int) :=
  (if last then lastAt else firstAt) (a.fetch d) x
def pathUnit (p : Path) (x : Int) (s d : Int) : Piece := ⟨s,d,expand p x⟩
def laneList (d : Desc g) (s t : Int) : Pieces :=
  (List.range d.band.width).map fun (i : Nat) => pathUnit d.band.p i (s+i) (t+i)
def instances (a : Image) (d : Desc a.graph) (last : Bool) :=
  (List.range d.band.width).map fun (i : Nat) => instantiate a d last i

theorem uniform (a : Image) (d : Desc a.graph) (idx : d ∈ a.ds)
    (last : Bool) (s t : Int) (ok : ∀ p ∈ laneList d s t, p.ok) :
    Inst a last (laneList d s t) (instances a d last) := by
  unfold laneList at ok ⊢
  unfold instances
  generalize List.range d.band.width = l at ok ⊢
  induction l with
  | nil => exact .nil
  | cons i l ih =>
    exact .cons d i idx (ok _ (List.mem_cons_self ..)) rfl
      (ih (fun p j => ok p (List.mem_cons_of_mem _ j)))

def driverCount (a : Image) :=
  (a.ds.map (fun d => (driver (layout d.band.width d.slice)).length)).sum

theorem drivers (a : Image) : driverCount a ≤ 2*a.ds.length := by
  unfold driverCount
  generalize a.ds = l
  induction l with
  | nil => simp
  | cons d l ih =>
    rw [List.map_cons,List.sum_cons,List.length_cons,driver]
    split <;> simp only [List.length_append,List.length_cons,List.length_nil] <;> omega

theorem with_drivers (a : Image) (wave : Nat) :
    storage a.graph a.P wave a.code + driverCount a ≤
      a.P + a.ds.length*(6+24*a.h) + wave ∧
    generation a.graph a.P wave a.code + driverCount a ≤
      3*a.P + a.ds.length*(7+27*a.h) + wave := by
  obtain ⟨u,v⟩ := program_size (meta_ok a.graph a.P) a.valid wave
  have h := drivers a
  unfold Image.code
  simp only [Nat.mul_add,Nat.mul_comm 2] at *
  omega
end Cycle.Seven
