import Compiler
import Reduction
namespace Cycle

def batchRun : List Call → RAM → RAM
  | [], m => m
  | c::cs, m => batchRun cs (run (lane c.path) c.base m).mem

theorem batch_append (cs ds m) :
    batchRun (cs++ds) m = batchRun ds (batchRun cs m) := by
  induction cs generalizing m with
  | nil => rfl
  | cons c cs ih => simp only [List.cons_append,batchRun,ih]

theorem batch_group (p x n m) :
    batchRun (callsAt p x n) m = (iterate (run (lane p)) 1 n x m).mem := by
  induction n generalizing x m with
  | zero => rfl
  | succ n ih => simp only [callsAt, batchRun, iterate, followed, ih]

variable {g : Graph}
theorem batch_execute (ys : Bands g) (m) :
    (execute ys m).mem = batchRun (calls ys) m := by
  induction ys generalizing m with
  | nil => rfl
  | cons b ys ih =>
    simp only [execute,followed,calls,batch_append,batch_group,group,run,wrap,ih,Int.add_zero]

theorem batch_effect {cs : List Call} (cl : ∀ c ∈ cs, closed c.es)
    (nd : (dsts (cover cs)).Nodup) (m) :
    (dsts (cover cs)).Perm (srcs (cover cs)) ∧
    Effect (cover cs) m (batchRun cs m) := by
  induction cs generalizing m with
  | nil => exact ⟨.refl _,by constructor <;> simp [cover,batchRun]⟩
  | cons c cs ih =>
    have ce := cl c (by simp)
    have append : cover (c::cs) = c.es ++ cover cs := rfl
    rw [append] at nd ⊢
    have d := nd
    rw [show dsts (c.es ++ cover cs) = dsts c.es ++ dsts (cover cs) from List.map_append] at d
    obtain ⟨dn,dr,_⟩ := disjoint_parts d
    obtain ⟨pr,er⟩ := ih (fun x hx => cl x (by simp [hx])) dr
      (run (lane c.path) c.base m).mem
    constructor
    · simpa [dsts,srcs] using (closed_perm ce).append pr
    · exact then_effect (lane_effect c ce dn m) er nd pr

def volumeOf (es : ES) := (es.filter Edge.live).length

theorem vol_append (a b : ES) : volumeOf (a++b) = volumeOf a + volumeOf b := by
  simp [volumeOf]

theorem expand_vol (p x) : volumeOf (expand p x) = real p := by
  induction p generalizing x with
  | leaf r s d => cases r <;> simp [volumeOf,expand,real]
  | cat a b ia ib => simp [expand,vol_append,real,ia,ib]
  | rep a k o t ih =>
    have mul (n : Nat) : volumeOf (copies (expand a) (x+o) t n) = n * real a := by
      induction n with
      | zero => simp [copies,volumeOf]
      | succ n iq => rw [copies,vol_append,ih,iq,Nat.succ_mul]
    exact mul (k+1)

theorem cover_vol (ys : Bands g) : volumeOf (cover (calls ys)) = mass real ys := by
  induction ys with
  | nil => rfl
  | cons b ys ih =>
    have k (n : Nat) (x : Int) :
        volumeOf (cover (callsAt b.p x n)) = n * real b.p := by
      induction n generalizing x with
      | zero => simp [callsAt,cover,volumeOf]
      | succ n iq =>
        change volumeOf (expand b.p x ++ cover (callsAt b.p (x+1) n)) = _
        rw [vol_append,expand_vol,iq,Nat.succ_mul,Nat.add_comm]
    have h (cs ds) : cover (cs++ds) = cover cs ++ cover ds := by simp [cover]
    rw [calls,h,vol_append,k,ih,mass_cons]

def Relocates (es : ES) (m r : RAM) :=
  (∀ e ∈ es, e.live = true → r.data e.dst = m.data e.src) ∧
  (∀ x ∉ dsts (es.filter Edge.live), r.data x = m.data x)

theorem spec {es : ES} {m r} (eff : Effect es m r) : Relocates es m r := by
  constructor
  · intro e he hr; simpa [value,hr] using eff.hit e he
  · intro x hx
    by_cases h : x ∈ dsts es
    · obtain ⟨e,i,rfl⟩ := List.mem_map.mp h
      have nv : e.live ≠ true :=
        fun hr => hx (List.mem_map_of_mem (List.mem_filter.mpr ⟨i,hr⟩))
      simpa [value,nv] using eff.hit e i
    · exact eff.miss x h

structure Valid (es : ES) : Prop where
  perm : (srcs es).Perm (dsts es)
  once : (srcs es).Nodup
  moved : ∀ e ∈ es, e.live = true → e.src ≠ e.dst

variable {es : ES} {ys : Bands g}
def program (bs : Bands g) := bs.map fromId

theorem correct (v : Valid es) (h : Reduce es [] (calls ys)) (m : RAM) :
    Relocates es m (play (program ys) m).mem ∧ (play (program ys) m).count = volumeOf es := by
  obtain ⟨cl,pe⟩ := finished h v.perm
  have nd := (pe.map Edge.dst).nodup_iff.mpr (v.perm.nodup_iff.mp v.once)
  unfold program
  rw [arena_replay]
  constructor
  · rw [batch_execute]
    exact spec ((batch_effect cl nd m).2.permute pe)
  · rw [(execute_cost ys m).2.2,(replay_cost ys).1,← cover_vol]
    exact (pe.filter Edge.live).length_eq
end Cycle
#print axioms Cycle.correct
