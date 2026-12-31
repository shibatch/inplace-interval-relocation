import Sweep

namespace Cycle.Plan
variable {L q s d P : Nat} {xs zs : RowList} {ms : Input}

-- R counts all submitted moves. The identities that were omitted
-- during normalization do not count towards the volume.
theorem phase_totals (v : validWidths L (normalize ms))
    (run : Run (initLabels (normalize ms)) xs zs q s d P) :
    s ≤ 20 * ms.length * bits L ∧ d ≤ 5*ms.length ∧
    P ≤ 10*ms.length + 400*ms.length*ms.length*bits L ∧
    bounded (1+85*ms.length*bits L) xs ∧ bounded (1+85*ms.length*bits L) zs := by
  obtain ⟨o,b,m⟩ := completion v
  have h := safe o b run
  have len := h.labels
  have nt := norm_length ms
  have n := phase_count h.pot (prod_limits h.sizes).1 h.empty (by omega)
  have ss : s ≤ 20 * ms.length * bits L :=
    Nat.le_trans n (Nat.mul_le_mul_right _ (by omega))
  have r : ms.length ≤ ms.length * bits L :=
    Nat.le_mul_of_pos_right _ (by unfold bits; omega)
  have z : 1+4*s+d ≤ 1+85*ms.length*bits L := by
    rw [Nat.mul_assoc 20] at ss
    rw [Nat.mul_assoc 85]; omega
  have pp := Nat.mul_le_mul
    (show 4 * (initLabels (normalize ms)).length ≤ 20*ms.length by omega) ss
  have id : 20*ms.length*(20*ms.length*bits L) = 400*ms.length*ms.length*bits L := by
    rw [show 400 = 20*20 by decide]; ac_rfl
  rw [id] at pp
  have space := h.space
  exact ⟨ss,by omega,by omega,raise h.active z,raise h.old z⟩

theorem theorem2 (v : validWidths L (normalize ms))
    (run : Run (initLabels (normalize ms)) xs zs q s d P) :
    P ≤ 410 * ms.length * ms.length * bits L := by
  have pp := (phase_totals v run).2.2.1
  have l : ms.length ≤ ms.length * ms.length * bits L := by
    by_cases z : ms.length = 0
    · simp [z]
    exact Nat.le_trans (Nat.le_mul_of_pos_left _ (by omega))
      (Nat.le_mul_of_pos_right _ (by unfold bits; omega))
  simp only [Nat.mul_assoc] at pp l ⊢
  omega

-- A historical node may be inspected at the prefix where it was made.
-- Children at arbitrary depth have no greater height than the root.
inductive Below : Path → Path → Prop where
  | root {a} : Below a a
  | l {a b p} : Below p a → Below p (.cat a b)
  | r {a b p} : Below p b → Below p (.cat a b)
  | child {a k o t p} : Below p a → Below p (.rep a k o t)

theorem below_height {p a} (h : Below p a) : ht p ≤ ht a := by
  induction h with
  | root => exact Nat.le_refl _
  | _ => simp only [ht]; omega

theorem depth_bound (v : validWidths L (normalize ms))
    (run : Run (initLabels (normalize ms)) xs zs q s d P)
    {a p} (ha : a ∈ xs ++ zs) (hp : Below p a.p) :
    ht p ≤ 1 + 85*ms.length*bits L := by
  obtain ⟨_,_,_,b,c⟩ := phase_totals v run
  apply Nat.le_trans (below_height hp)
  rcases List.mem_append.mp ha with i|j
  · exact b a i
  · exact c a j

theorem theorem3 (v : validWidths L (normalize ms))
    (run : Run (initLabels (normalize ms)) xs zs q s d P)
    {a p} (ha : a ∈ xs ++ zs) (hp : Below p a.p)
    {g cnt i} (ann : Annotated g cnt) (ref : At g i p) (x : Int) :
    ht p ≤ 1 + 85*ms.length*bits L ∧
    (∀ r < edges p, query g cnt (ht p) ⟨i,x,r⟩ = (expand p x)[r]?) ∧
    (∀ r k, r+(k+1) ≤ edges p →
      (pullWindow g cnt ⟨i,x,r,k+1,ht p⟩) =
        some ((expand p x)[r]?, ⟨i,x,r+1,k,ht p⟩)) := by
  refine ⟨depth_bound v run ha hp,fun _ e => rank_exact ann ref _ e (Nat.le_refl _),?_⟩
  intro r k e
  simp only [pullWindow,rank_exact ann ref x (show r < edges p by omega) (Nat.le_refl _)]
end Cycle.Plan
#print axioms Cycle.Plan.theorem2
#print axioms Cycle.Plan.theorem3
