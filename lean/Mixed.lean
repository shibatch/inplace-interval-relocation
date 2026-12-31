import Metrics
namespace Cycle.Seven.Flow
variable {g : Graph7} {n : Nat} {roots : List (Nat × Nat)}
-- Point observation on the recursively invoked program, including internal
-- nodes. A positive score means there was an invocation at that width.
def observe (i w : Nat) : Score := fun j x => if j=i ∧ x=w then 1 else 0

theorem observation (o : Ordered g n) (v : ∀ p ∈ roots, p.1 < n) {i} (h : i < n) (w) :
    0 < rootTotal (eval g (observe i w)) roots ↔ w ∈ history g n roots i := by
  rw [← exact_count g n roots o v]
  generalize history g n roots = d
  have none (j) (ne : j ≠ i) (xs) : total (observe i w j) xs = 0 := by
    induction xs <;> simp_all [observe,total]
  have low (k) (le : k ≤ i) : pending (observe i w) d k = 0 := by
    induction k with
    | zero => rfl
    | succ k ih => rw [pending,ih (by omega),none k (by omega)]
  have seen (xs) : 0 < total (observe i w i) xs ↔ w ∈ xs := by
    induction xs with
    | nil => simp [total]
    | cons x xs ih =>
      rw [total,List.mem_cons]
      by_cases z : x=w
      · simp [observe,z]; omega
      · simp [observe] at ih
        simpa [observe,z,Ne.symm z] using ih
  clear v o
  induction n with
  | zero => omega
  | succ k ih =>
    rw [pending]
    by_cases e : k = i
    · subst k; rw [low _ (by omega),Nat.zero_add,seen]
    · rw [none k e,Nat.add_zero]; exact ih (by omega)

def Seen (g : Graph7) (roots : List (Nat × Nat)) (i w : Nat) :=
  0 < rootTotal (eval g (observe i w)) roots

theorem mixed (o : Ordered g n) (v : ∀ p ∈ roots, p.1 < n) {i} (h : i < n) :
    (compileFlow g n roots i).tag = .mixed ↔
      ∃ x, Seen g roots i x ∧ ∃ y, Seen g roots i y ∧ x ≠ y := by
  simp only [Seen,observation o v h]
  exact (width_exact g n roots i).2.2.1

theorem fixed (o : Ordered g n) (v : ∀ p ∈ roots, p.1 < n) {i} (h : i < n) {w} :
    (compileFlow g n roots i).tag = .fixed w ↔
      Seen g roots i w ∧ ∀ x, Seen g roots i x → x = w := by
  simp only [Seen,observation o v h]
  rw [(width_exact g n roots i).2.1 w]
  constructor
  · rintro ⟨ne,f⟩
    obtain ⟨x,i⟩ := List.exists_mem_of_ne_nil _ ne
    exact ⟨f x i ▸ i,f⟩
  · rintro ⟨m,f⟩
    exact ⟨List.ne_nil_of_mem m,f⟩

-- Forget managed offsets of the earlier indexed reverse compiler. Strides
-- change addresses, never multiplicity or the inherited lane width.
def erase : Instr → Node
  | .skip => .skip
  | .move _ _ => .move .managed .managed none
  | .seq j k => .seq j k
  | .loop j n _ _ => .loop j n none

def flowGraph (g : Graph) : Graph7 := erase ∘ lower ∘ g
theorem generic_calls {G : Graph} {p i} (a : At G i p) (w : Nat) :
    eval (flowGraph G) (charge C (flowGraph G)) i w = real p := by
  induction a with
  | @leaf i b s d e =>
    rw [eval]
    cases b <;> simp [charge,flowGraph,e,lower,erase,C,touches,managed,real]
  | @cat i j k a b e f t _ _ ih jh =>
    rw [eval]
    have z : flowGraph G i = .seq k j := by simp [flowGraph,e,lower,erase]
    have q : charge C (flowGraph G) i w = 0 := by simp [charge,z]
    simp [z,q,t,f,ih,jh,real,Nat.add_comm]
  | @rep i j a k o t e f _ ih =>
    rw [eval]
    have z : flowGraph G i = .loop j (k+1) none := by simp [flowGraph,e,lower,erase]
    have q : charge C (flowGraph G) i w = 0 := by simp [charge,z]
    simp [z,q,f,ih,real]

def contributions : Node → Nat
  | .seq _ _ => 2
  | .loop .. => 1
  | _ => 0
theorem linear_visits (g : Graph7) (n : Nat) :
    n + sumRows (fun i => contributions (g i)) n ≤ 3*n := by
  induction n with
  | zero => exact Nat.le_refl _
  | succ n ih =>
    rw [sumRows]
    have b : contributions (g n) ≤ 2 := by cases g n <;> simp [contributions]
    omega
end Cycle.Seven.Flow
