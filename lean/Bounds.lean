import Pot
namespace Cycle.Plan

def phase (s : Bool) (w : Label) (ls tail : RowList) :=
  {w with w := left w.w ls} :: (editAll s w (span ls) 0 ls ++ tail)
def merge (a b : Label) := Label.mk a.w (.cat a.p b.p)

-- Cost projection: arbitrary label permutations are free changes of view.
-- q is 1 after a deletion and the last residual otherwise. The first
-- loser in the next phase is that residual (or any positive label at
-- a chain boundary). Allow >= q to prove a slightly stronger theorem.
-- track s strict phases, d deletions and P fresh records, descriptors
-- included. Active roots and frozen groups remain separate.
inductive Run (input : RowList) :
    RowList → RowList → Nat → Nat → Nat → Nat → Prop where
  | init : Run input input [] 1 0 0 input.length
  | perm {xs zs ys q s d P} : Run input xs zs q s d P → xs.Perm ys →
      Run input ys zs q s d P
  | step {w a l t zs q s d P} (dir : Bool) :
      Run input (w::((a::l)++t)) zs q s d P → q ≤ a.w → a.w < w.w →
      Run input (phase dir w (a::l) t) zs (left w.w (a::l)) (s+1) d
        (P + fresh w.w (span (a::l)) 0 (a::l))
  | tie {a b xs zs q s d P} : Run input (a::b::xs) zs q s d P → a.w = b.w →
      Run input (merge a b :: xs) zs 1 s (d+1) (P+1)
  | emit {a xs zs q s d P} : Run input (a::xs) zs q s d P →
      Run input xs (a::zs) 1 s (d+1) (P+1)

structure Safe (L M : Nat) (xs zs : RowList) (q s d P : Nat) : Prop where
  sizes : ok L xs
  labels : xs.length + d = M
  prev : q ≤ cap L
  empty : q ≤ cap L ^ M
  pot : Potential L M d s q (prod xs)
  space : P ≤ M + 4*M*s + d
  active : bounded (1+4*s+d) xs
  old : bounded (1+4*s+d) zs

variable {L M q s d P : Nat} {xs zs input : RowList}
theorem raise {i j xs} (a : bounded i xs) (b : i ≤ j) : bounded j xs :=
  fun y h => Nat.le_trans (a y h) b

theorem safe (initial : ok L input) (leaves : bounded 1 input)
    (run : Run input xs zs q s d P) :
    Safe L input.length xs zs q s d P := by
  induction run with
  | init =>
    exact ⟨initial,rfl,cap_pos _,Nat.pow_pos (cap_pos _),pot_init initial,
      by simp,leaves,by simp [bounded]⟩
  | perm _ p ih =>
    refine ⟨fun x h => ih.sizes _ (p.mem_iff.mpr h),by rw [← p.length_eq]; exact ih.labels,
      ih.prev,ih.empty,?_,ih.space,fun x h => ih.active _ (p.mem_iff.mpr h),ih.old⟩
    rw [← prod_perm p]; exact ih.pot
  | @step w a l t zs q s d P dir _ first gt ih =>
    obtain ⟨ho,len,_,_,pot,sp,bd,old⟩ := ih
    have sm := first_loss w.w a l gt
    have al : 0 < w.w ∧ w.w ≤ L := ho w (by simp)
    have hw := bd w (by simp)
    have remok : ok L (a::l) := fun y hy => ho y (List.mem_cons_of_mem _ (List.mem_append_left _ hy))
    have remb : bounded (1+4*s+d) (a::l) := fun y hy => bd y (List.mem_cons_of_mem _ (List.mem_append_left _ hy))
    obtain ⟨ll,pp,oo,bb⟩ := edit_facts dir w (span (a::l)) 0 _ L _ hw remok remb
    have small : left w.w (a::l) ≤ cap L := by have := cap_ge L; omega
    have pos : 1 ≤ input.length := by rw [← len]; simp only [List.length_cons]; omega
    have height : 1+4*(s+1)+d = 1+4*s+d+4 := by omega
    constructor
    · simp only [phase,ok,List.forall_mem_cons,List.forall_mem_append]
      exact ⟨by omega, oo,fun y hy => ho y (by simp [hy])⟩
    · simp only [phase,List.length_cons,List.length_append,ll] at len ⊢
      omega
    · exact small
    · exact Nat.le_trans small (by simpa using Nat.pow_le_pow_right (cap_pos L) pos)
    · simp only [phase,prod,prod_app] at pot ⊢
      simp only [prod] at pp
      rw [pp]
      exact pot_phase pot al.1 (by omega)
    · have f := (fresh_bounds w.w a l gt).2
      rw [Nat.mul_succ]
      simp only [List.length_cons,List.length_append] at len f
      omega
    · rw [height]
      simp only [phase,bounded,List.forall_mem_cons,List.forall_mem_append]
      exact ⟨by omega,bb,fun y hy => Nat.le_trans (bd y (by simp [hy])) (by omega)⟩
    · exact raise old (by omega)
  | @tie a b xs zs q s d P _ eq ih =>
    obtain ⟨ho,len,prev,_,pot,sp,bd,old⟩ := ih
    simp only [ok,bounded,List.forall_mem_cons] at ho bd
    refine ⟨?_,by simp only [List.length_cons] at len ⊢; omega,cap_pos _,
      Nat.pow_pos (cap_pos _),pot_drop pot ?_ prev,by omega,?_,raise old (by omega)⟩
    · simp only [ok,List.forall_mem_cons,merge]; exact ⟨ho.1,ho.2.2⟩
    · simp only [prod,merge]
      exact Nat.mul_le_mul_left _ (Nat.le_mul_of_pos_left _ ho.2.1.1)
    · simp only [bounded,List.forall_mem_cons,merge,ht]
      exact ⟨by omega,raise bd.2.2 (by omega)⟩
  | @emit a xs zs q s d P _ ih =>
    obtain ⟨ho,len,prev,_,pot,sp,bd,old⟩ := ih
    simp only [ok,bounded,List.forall_mem_cons] at ho bd
    refine ⟨ho.2,by simp only [List.length_cons] at len; omega,cap_pos _,
      Nat.pow_pos (cap_pos _),pot_drop pot (Nat.le_mul_of_pos_left _ ho.1.1) prev,
      by omega,raise bd.2 (by omega),?_⟩
    simp only [bounded,List.forall_mem_cons]
    exact ⟨by omega,raise old (by omega)⟩
end Cycle.Plan
