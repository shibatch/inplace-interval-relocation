import Propagate
namespace Cycle.Seven.Flow
-- Reference semantics: follow both calls even if their IDs coincide.
-- A loop rebinds before calling its child. charge can inspect every visit.
abbrev Score := Nat → Nat → Nat
def down (f : Score) (i j w : Nat) := if j < i then f j w else 0

def eval (g : Graph7) (charge : Score) (i w : Nat) : Nat :=
  let child := fun j x => if _h : j < i then eval g charge j x else 0
  charge i w + match g i with
  | .seq a b => child a w + child b w
  | .loop a n b => n * child a (b.getD w)
  | _ => 0
termination_by i

def total (f : Nat → Nat) : List Nat → Nat
  | [] => 0
  | x::l => f x + total f l

def pending (f : Score) (d : ArrayOf (List Nat)) : Nat → Nat
  | 0 => 0
  | n+1 => pending f d n + total (f n) (d n)

theorem total_add (f a b) : total f (a++b) = total f a + total f b := by
  induction a <;> simp_all [total,Nat.add_assoc]

theorem deposit (f d i xs n) (h : i < n) :
    pending f (addAt (· ++ ·) d i xs) n = pending f d n + total (f i) xs := by
  induction n with
  | zero => omega
  | succ n ih =>
    rw [pending,pending]
    by_cases z : n = i
    · subst i
      have t (k) (le : k ≤ n) : pending f (addAt (· ++ ·) d n xs) k = pending f d k := by
        induction k with
        | zero => rfl
        | succ k ih =>
          rw [pending,pending,ih (by omega)]
          simp [addAt,show k ≠ n by omega]
      rw [t n (by omega)]
      simp [addAt,total_add,Nat.add_assoc]
    · rw [ih (by omega)]
      simp [addAt,z]; omega

theorem loop_total (f n b xs) :
    total f (copiesOf (bind b xs) n) = total (fun w => n*f (b.getD w)) xs := by
  have a (k) : total f (copiesOf (bind b xs) k) = k*total f (bind b xs) := by
    induction k with
    | zero => simp [copiesOf,total]
    | succ k ih => rw [copiesOf,total_add,ih,Nat.succ_mul,Nat.add_comm]
  rw [a]
  clear a
  induction xs with
  | nil => simp [bind,total]
  | cons x l ih => simp only [bind,List.map_cons,total,Nat.mul_add] at *; rw [ih]

theorem total_seq (f g l) : total (fun x => f x + g x) l = total f l + total g l := by
  induction l with
  | nil => rfl
  | cons a l ih => simp only [total,ih]; omega

theorem recursive_count (g n) (o : Ordered g n) (c : Score) (d : ArrayOf (List Nat)) :
    pending c (sweep expandStep g n d) n = pending (eval g c) d n := by
  induction n generalizing d with
  | zero => rfl
  | succ n ih =>
    have ord : Ordered g n := fun i h => o i (by omega)
    have z := o n (by omega)
    let d' := expandStep (g n) (d n) d
    rw [sweep,pending,pending,ih ord]
    have fix : sweep expandStep g n d' n = d' n := stable _ _ _ _ ord _ _ (by omega)
    rw [fix]
    have t : d' n = d n := by
      unfold d' expandStep
      cases e : g n <;> rw [e] at z <;> simp only [Earlier] at z <;> simp only [push,addAt]
      all_goals repeat' split
      all_goals first | rfl | omega
    rw [t]
    have eq : eval g c n = fun w => c n w + match g n with
        | .seq a b => eval g c a w + eval g c b w
        | .loop a k b => k * eval g c a (b.getD w)
        | _ => 0 := by
      funext w
      rw [eval]
      cases e : g n <;> rw [e] at z <;> simp only [Earlier] at z
      all_goals dsimp only; repeat' split
      all_goals first | rfl | omega
    rw [eq,total_seq]
    unfold expandStep
    have nilCharge (xs) : total (fun _ => 0) xs = 0 := by induction xs <;> simp_all only [total,Nat.zero_add]
    cases e : g n <;> rw [e] at z <;> simp only [Earlier] at z <;> simp only [push,nilCharge,Nat.add_zero]
    · rw [deposit _ _ _ _ _ z.2,deposit _ _ _ _ _ z.1,total_seq]; omega
    · rw [deposit _ _ _ _ _ z,loop_total]; omega

def rootTotal (f : Score) (roots : List (Nat × Nat)) :=
  (roots.map (fun p => f p.1 p.2)).sum

theorem exact_count (g n roots) (o : Ordered g n)
    (valid : ∀ p ∈ roots, p.1 < n) (c : Score) :
    pending c (history g n roots) n = rootTotal (eval g c) roots := by
  rw [history,recursive_count g n o]
  induction roots with
  | nil =>
    suffices ∀ k, pending (eval g c) (fun _ => []) k = 0 from this _
    intro k
    induction k <;> simp_all only [pending,total,Nat.add_zero]
  | cons p l ih =>
    obtain ⟨i,w⟩ := p
    have h := valid (i,w) (by simp)
    rw [seed,deposit _ _ _ _ _ h,ih (fun p j => valid p (by simp [j]))]
    simp [rootTotal,total,Nat.add_comm]
end Cycle.Seven.Flow
