import ScaleInput
namespace Cycle.Plan

def scaleP (k : Nat) : Path → Path
  | .leaf r s d => .leaf r (k*s) (k*d)
  | .cat a b => .cat (scaleP k a) (scaleP k b)
  | .rep a n o t => .rep (scaleP k a) n (k*o) (k*t)
def scaleR (k : Nat) : Row → Row
  | .leaf r s d => .leaf r (k*s) (k*d)
  | .cat a b => .cat a b
  | .rep a n o t => .rep a n (k*o) (k*t)
def scaleLabel (k : Nat) (a : Label) := Label.mk (k*a.w) (scaleP k a.p)
def scaleList (k : Nat) (xs : RowList) := xs.map (scaleLabel k)

theorem table_scale {g i p} (k) (a : At g i p) :
    At (fun j => scaleR k (g j)) i (scaleP k p) := by
  induction a with
  | leaf h => exact .leaf (by rw [h];rfl)
  | cat h l r _ _ ia ib => exact .cat (by rw [h];rfl) l r ia ib
  | rep h l _ ia => exact .rep (by rw [h];rfl) l ia

theorem annotations (k p) :
    edges (scaleP k p) = edges p ∧ real (scaleP k p) = real p ∧
    ht (scaleP k p) = ht p ∧ nodes (scaleP k p) = nodes p := by
  induction p <;> simp_all [edges,real,ht,nodes,scaleP]

-- The physical group seed is the source of the first edge.
def seed : Path → Int
  | .leaf _ s _ => s
  | .cat a _ => seed a
  | .rep a _ o _ => seed a + o
theorem seed_scale (k p) : seed (scaleP k p) = k * seed p := by
  induction p <;> simp_all [seed,scaleP,Int.mul_add]

theorem scale_span (k xs) : span (scaleList k xs) = k * span xs := by
  unfold scaleList
  induction xs <;> simp_all [span,scaleLabel,Nat.mul_add]

variable {k : Nat}
theorem init_scale (hk : 0 < k) (ms) :
    initLabels (normalize (grow k ms)) = scaleList k (initLabels (normalize ms)) := by
  rw [norm_scale hk]
  unfold initLabels; rw [virtual_scale hk]
  simp [initLabels,virtual_scale hk,grow,scaleList,Function.comp_def,asLeaf,
    Move.scale,scaleLabel,scaleP,Int.natCast_mul]

theorem quotient_scale (hk : 0 < k) (W B : Nat) :
    quotient (k*W) (k*B) = quotient W B := by
  by_cases z : W = 0
  · simp [quotient,z]
  by_cases b : B = 0
  · simp [quotient,b]
  have p : 0 < B := by omega
  let q := (W-1)/B
  have l : q*B < W := by have a : q*B ≤ W-1 := Nat.div_mul_le_self _ _; omega
  have u : W-1 < (q+1)*B := (Nat.div_lt_iff_lt_mul p).mp (Nat.lt_succ_self q)
  have lo := Nat.mul_lt_mul_of_pos_left l hk
  have hi := Nat.mul_le_mul_left k (show W ≤ (q+1)*B by omega)
  rw [Nat.mul_left_comm k q] at lo
  rw [Nat.mul_left_comm k (q+1)] at hi
  have := Nat.mul_pos hk (show 0 < W by omega)
  exact Nat.div_eq_of_lt_le (k:=q) (by omega) (by omega)

theorem rem_scale (hk : 0 < k) (W B) : rem (k*W) (k*B) = k * rem W B := by
  simp only [rem,quotient_scale hk,Nat.mul_sub,Nat.mul_left_comm]

theorem left_scale (hk : 0 < k) (W xs) : left (k*W) (scaleList k xs) = k * left W xs := by
  have aux (w : Nat) : residual (k*w) (scaleList k xs) = k * residual w xs := by
    unfold scaleList
    induction xs generalizing w with
    | nil => rfl
    | cons a l ih =>
      simp only [List.map_cons,residual,scaleLabel,Nat.mul_lt_mul_left hk]
      split
      · rw [← Nat.mul_sub]; exact ih _
      · rfl
  rw [left,left,scale_span,rem_scale hk,aux]

theorem elementary_scale (k s a b w d) :
    elementary s (scaleP k a) (scaleP k b) (k*w) (k*d) = scaleP k (elementary s a b w d) := by
  cases s <;> simp [elementary,joined,scaleP,Int.mul_sub,Int.natCast_mul]

theorem phase_path_scale (k s a b q W u B) :
    phasePath s (scaleP k a) (scaleP k b) q (k*W) (k*u) (k*B) =
    scaleP k (phasePath s a b q W u B) := by
  cases s <;> simp [phasePath,joined,scaleP,Int.natCast_mul,Int.mul_sub,
    Int.mul_neg,Int.mul_left_comm]

theorem edit_scale (hk : 0 < k) (s w a B u) :
    edit s (scaleLabel k w) (scaleLabel k a) (k*B) (k*u) =
      scaleLabel k (edit s w a B u) := by
  have f (q) : first s (scaleLabel k w) (scaleP k a.p) q (k*B) (k*(u+a.w)) =
      scaleP k (first s w a.p q B (u+a.w)) := by
    cases q with
    | zero => rfl
    | succ n => exact phase_path_scale _ _ _ _ _ _ _ _
  unfold edit
  simp only [scaleLabel,← Nat.mul_add,quotient_scale hk,rem_scale hk,← Nat.mul_sub,
    Nat.mul_lt_mul_left hk]
  have z := f (quotient w.w B)
  unfold scaleLabel at z
  rw [z]
  split <;> simp [elementary_scale]

theorem editAll_scale (hk : 0 < k) (s w B u xs) :
    editAll s (scaleLabel k w) (k*B) (k*u) (scaleList k xs) =
      scaleList k (editAll s w B u xs) := by
  unfold scaleList
  induction xs generalizing u with
  | nil => rfl
  | cons a l ih =>
    simp only [List.map_cons,editAll,edit_scale hk]
    rw [show k*u + (scaleLabel k a).w = k*(u+a.w) by simp [scaleLabel,Nat.mul_add],ih]

theorem fresh_scale (hk : 0 < k) (W B u xs) :
    fresh (k*W) (k*B) (k*u) (scaleList k xs) = fresh W B u xs := by
  unfold scaleList
  induction xs generalizing u with
  | nil => rfl
  | cons a l ih =>
    simp only [List.map_cons,fresh,scaleLabel,← Nat.mul_add,rem_scale hk,quotient_scale hk,
      Nat.mul_lt_mul_left hk,ih]
end Cycle.Plan

namespace Cycle.Plan
variable {k : Nat}
theorem scale_phase (hk : 0 < k) (s w l t) :
    phase s (scaleLabel k w) (scaleList k l) (scaleList k t) =
      scaleList k (phase s w l t) := by
  have a := editAll_scale hk s w (span l) 0 l
  rw [Nat.mul_zero] at a
  simp only [phase,scale_span,a]
  simp only [scaleLabel,left_scale hk]
  simp [scaleList,scaleLabel]

theorem scale_run {input xs zs q s d P} (hk : 0 < k) (run : Run input xs zs q s d P) :
    ∃ q', q' ≤ k*q ∧ Run (scaleList k input) (scaleList k xs) (scaleList k zs) q' s d P := by
  induction run with
  | init =>
    refine ⟨1,by simpa,?_⟩
    simpa [scaleList] using (Run.init (input:=scaleList k _))
  | perm _ p ih =>
    obtain ⟨z,a,b⟩ := ih
    exact ⟨z,a,b.perm (p.map _)⟩
  | @step w a l t zs q s d P dir r prev gt ih =>
    obtain ⟨z,j,u⟩ := ih
    have b : Run (scaleList k input) (scaleLabel k w :: (scaleLabel k a :: scaleList k l ++ scaleList k t))
        (scaleList k zs) z s d P := by simpa [scaleList] using u
    have e := Run.step dir b (Nat.le_trans j (Nat.mul_le_mul_left k prev))
      (Nat.mul_lt_mul_of_pos_left gt hk)
    have f := fresh_scale hk w.w (span (a::l)) 0 (a::l)
    rw [Nat.mul_zero] at f
    rw [← scale_phase hk]
    refine ⟨k * left w.w (a::l),Nat.le_refl _,?_⟩
    rw [← left_scale hk,← f,← scale_span]
    exact e
  | @tie a b xs zs q s d P r eq ih =>
    obtain ⟨z,j,u⟩ := ih
    refine ⟨1,by simpa,?_⟩
    exact Run.tie (a:=scaleLabel k a) (b:=scaleLabel k b)
      (xs:=scaleList k xs) u (congrArg (k*·) eq)
  | @emit a xs zs q s d P r ih =>
    obtain ⟨z,j,u⟩ := ih
    exact ⟨1,by simpa,Run.emit (a:=scaleLabel k a) (xs:=scaleList k xs) u⟩

def moved (ms : Input) := (ms.map (fun a => if a.s = a.d then 0 else a.w)).sum
theorem volume_scale (hk : 0 < k) (ms) : moved (grow k ms) = k * moved ms := by
  unfold moved grow
  induction ms with
  | nil => simp
  | cons a ms ih =>
    simp only [List.map_cons,List.sum_cons,Move.scale,keq hk,ih,Nat.mul_add]
    split <;> simp

theorem lemma2 {ms xs zs q s d P} (hk : 0 < k)
    (r : Run (initLabels (normalize ms)) xs zs q s d P) :
    moved (grow k ms) = k * moved ms ∧
    (∃ q', Run (initLabels (normalize (grow k ms))) (scaleList k xs)
      (scaleList k zs) q' s d P) ∧
    (∀ a ∈ xs ++ zs, (scaleLabel k a).w = k*a.w ∧
      seed (scaleP k a.p) = k * seed a.p ∧ ht (scaleP k a.p) = ht a.p ∧
      edges (scaleP k a.p) = edges a.p ∧ real (scaleP k a.p) = real a.p) ∧
    (∀ H, span (scaleList k xs) ≤ k*H ↔ span xs ≤ H) := by
  obtain ⟨z,_,t⟩ := scale_run hk r
  rw [init_scale hk]
  exact ⟨volume_scale hk _,⟨z,t⟩,fun a _ => ⟨rfl,seed_scale _ _,
    (annotations k a.p).2.2.1,(annotations k a.p).1,(annotations k a.p).2.1⟩,
    fun H => by rw [scale_span,Nat.mul_le_mul_left_iff hk]⟩
end Cycle.Plan
#print axioms Cycle.Plan.lemma2
#print axioms Cycle.Plan.table_scale
