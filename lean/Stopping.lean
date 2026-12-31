import Accounting
import Progress
namespace Cycle.Six
variable {I : ES} {S D : Pieces} {cs : List Call}

-- Lift the permutation of addresses to the destination order.
theorem arrange {xs ys : List Int} (p : xs.Perm ys) (l : Pieces) (e : stops l = xs) :
    ∃ t : Pieces, l.Perm t ∧ stops t = ys := by
  induction p generalizing l with
  | nil => exact ⟨l,.refl _,e⟩
  | cons a _ ih =>
    cases l with
    | nil => contradiction
    | cons b l =>
      obtain ⟨h,j⟩ := List.cons.inj e
      obtain ⟨t,k,f⟩ := ih l j
      exact ⟨b::t,k.cons _,by change b.d :: stops t = _; rw [h,f]⟩
  | swap a b rest =>
    cases l with
    | nil => contradiction
    | cons c t =>
      cases t with
      | nil => simp [stops] at e
      | cons d t =>
        simp only [stops,List.map_cons,List.cons.injEq] at e
        exact ⟨d::c::t,List.Perm.swap _ _ _,by simp [stops,e.1,e.2.1,e.2.2]⟩
  | trans _ _ ih jh =>
    obtain ⟨m,k,j⟩ := ih l e
    obtain ⟨n,g,f⟩ := jh m j
    exact ⟨n,k.trans g,f⟩

theorem start_rows (v : Valid I) : ∃ D, Trace I (initial I) D [] := by
  obtain ⟨t,h,j⟩ := arrange v.perm.symm (initial I)
    (by simp [stops,initial,dsts,Function.comp_def])
  exact ⟨t,.init (.refl _) h (by simpa [initial,starts,srcs,Function.comp_def] using j.symm)⟩

-- No restriction on H, including H = 0.
theorem reach_threshold (v : Valid I) (H : Nat) :
    ∃ S D cs, Trace I S D cs ∧ S.length ≤ H := by
  obtain ⟨d,t⟩ := start_rows v
  suffices ∀ S D cs, Trace I S D cs → ∃ A B out, Trace I A B out ∧ A.length ≤ H from
    this _ _ _ t
  intro s
  induction n : s.length using Nat.strongRecOn generalizing s with
  | ind n ih =>
    intro y z e
    by_cases fit : s.length ≤ H
    · exact ⟨_,_,_,e,fit⟩
    obtain ⟨a,b,c,q,l⟩ := progress v e (by intro j; simp [j] at fit)
    exact ih _ (by omega) a rfl b (c++z) q

-- One possible execution for every finite threshold list. The stronger
-- correctness theorem quantifies over all admissible executions.
inductive WithLimits (K : Nat) : List Nat → ES → RAM → RAM → Stats → Nat → Nat → Prop where
  | last {S D cs I m} : Trace I S D cs → S.length ≤ K →
    WithLimits K [] I m (snapshot S cs m) (snapCost S cs m) 0 S.length
  | more {S D cs I m u st total Q H hs} (ss : Slices) : Trace I S D cs →
    S.length ≤ H → S.Perm ss.flatten → (∀ s ∈ ss, s.length ≤ K) →
    WithLimits K hs (residual ss.flatten) (doStage ss cs m) u st total Q →
    WithLimits K (H::hs) I m u
      ⟨volumeOf (stageEdges ss.flatten cs) + st.managed,
        traffic ss + st.scratch,max (peak ss) st.peak⟩ (sigma S + total) Q

theorem forget {K hs m u st total Q} (w : WithLimits K hs I m u st total Q) :
    Execute K I m u st total Q := by
  induction w with
  | last t k => exact .final t k
  | more ss t _ p k _ ih => exact .reuse ss t p k ih

theorem exists_schedule {K} (k : 0 < K) (hs : List Nat) (v : Valid I) (m : RAM) :
    ∃ u st total Q, WithLimits K hs I m u st total Q := by
  induction hs generalizing I m with
  | nil =>
    obtain ⟨s,d,c,t,f⟩ := reach_threshold v K
    exact ⟨_,_,_,_,.last t f⟩
  | cons H hs ih =>
    obtain ⟨s,d,c,t,f⟩ := reach_threshold v H
    obtain ⟨ss,e,cap⟩ := can_slice k s
    have p := List.Perm.of_eq e.symm
    have h := reorder (lemma1_rows v t).1 p
    obtain ⟨u,st,total,Q,w⟩ := ih (residual_valid h.balance (unique_starts v h)) (doStage ss c m)
    exact ⟨_,_,_,_,.more ss t f p cap w⟩

-- ceil((n-H)/b) with positive n-H. Each earlier pass is still above H.
def passesUntil (n H b q : Nat) := min q ((n-H-1)/b+1)

theorem first_boundary {n H b q : Nat} (above : H < n) (pos : 0 < b) :
    let j := passesUntil n H b q
    j ≤ q ∧ (∀ i < j, H < n-i*b) ∧ (j=q ∨ n-j*b ≤ H) := by
  dsimp only [passesUntil]
  refine ⟨Nat.min_le_left _ _,?_,?_⟩
  · intro i hi
    have z := (Nat.le_div_iff_mul_le pos).mp
      (show i ≤ (n-H-1)/b by omega)
    omega
  · by_cases z : q ≤ (n-H-1)/b+1
    · exact .inl (Nat.min_eq_left z)
    · right
      rw [Nat.min_eq_right (by omega)]
      have d := (Nat.div_lt_iff_lt_mul pos).mp (Nat.lt_succ_self ((n-H-1)/b))
      rw [Nat.succ_eq_add_one] at d
      omega

-- Amplification ratios are represented by exact cross products.
theorem amplification {V Q : Nat} {st : Stats} (v : 0 < V)
    (a : st.managed = V) (b : st.scratch = Q) :
    st.managed / V = 1 ∧ (st.managed + st.scratch)*V = V*V + Q*V := by
  rw [a,b,Nat.div_self v,Nat.add_mul]
  exact ⟨rfl,rfl⟩

theorem closed_result {K} (k : 0 < K) (hs : List Nat) (v : Valid I) (live : RealOnly I)
    (m : RAM) :
    ∃ u st total Q, WithLimits K hs I m u st total Q ∧
      Relocates I m u ∧ st.peak ≤ K ∧ Q ≤ K ∧
      I.length ≤ st.managed ∧ st.managed - I.length ≤ total ∧
      st.scratch = total+Q ∧ st.managed + st.scratch ≤ I.length+2*total+Q ∧
      total ≤ I.length ∧ st.managed ≤ 2*I.length := by
  obtain ⟨u,st,total,Q,h⟩ := exists_schedule k hs v m
  obtain ⟨r,p,f,j⟩ := theorem5 v live (forget h)
  exact ⟨_,_,_,_,h,r,p,f,managed_lower v live (forget h),j⟩
end Cycle.Six
