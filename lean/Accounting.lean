import Chapter6
namespace Cycle.Six
variable {S : Pieces} {cs : List Call} {I : ES}

-- Reconstruct the write counts by following issued operations.
def counted (e : Edge) := if e.live then 1 else 0
def backWrites : ES → Nat
  | [] => 0
  | e::l => backWrites l + counted e

theorem back_count (es) : backWrites es = volumeOf es := by
  induction es with
  | nil => rfl
  | cons e l ih =>
    cases z : e.live <;> simp [backWrites,volumeOf,List.filter_cons,counted,z,ih,Nat.add_comm]

def restored : Pieces → Nat
  | [] => 0
  | a::l => restored l + backWrites a.es
def drained : Pieces → Nat
  | [] => 0
  | a::l => drained l + backWrites (ring a)
def allDrained : Slices → Nat
  | [] => 0
  | s::ss => drained s + allDrained ss
def issued : List Call → RAM → Nat
  | [],_ => 0
  | c::l,m =>
    let r := run (lane c.path) c.base m
    r.count + issued l r.mem

theorem issued_count (cs m) : issued cs m = volumeOf (cover cs) := by
  induction cs generalizing m with
  | nil => rfl
  | cons c cs ih =>
    change _ = volumeOf (expand c.path c.base ++ cover cs)
    rw [vol_append,expand_vol,issued,ih,(run_cost _ _ _).2.2,(lane_cost _).2.2]

theorem restored_count (S) : restored S = volumeOf (paths S) := by
  induction S with
  | nil => rfl
  | cons a l ih =>
    change _ = volumeOf (a.es ++ paths l)
    rw [restored,back_count,ih,vol_append,Nat.add_comm]

theorem drained_count (S) : drained S = volumeOf (rings S) := by
  induction S with
  | nil => rfl
  | cons a l ih =>
    change _ = volumeOf (ring a ++ rings l)
    rw [drained,back_count,ih,vol_append,Nat.add_comm]

theorem stage_count (ss : Slices) (cs m) :
    allDrained ss + issued cs (sliced ss m) = volumeOf (stageEdges ss.flatten cs) := by
  rw [issued_count,stageEdges,vol_append]
  congr 1
  induction ss with
  | nil => rfl
  | cons a ss ih =>
    rw [allDrained,drained_count,ih,List.flatten_cons,
      show rings (a ++ ss.flatten) = rings a ++ rings ss.flatten by simp [rings],vol_append]

theorem snapshot_count (S cs m) :
    restored S + issued cs (restore S (save S m) m) = (snapCost S cs m).managed := by
  rw [restored_count,issued_count]; rfl

theorem charged (v : Valid I) (live : RealOnly I) (h : Invariant I S cs) :
    I.length ≤ volumeOf (stageEdges S cs) + (residual S).length := by
  have all := fun e (i : e ∈ paths S ++ cover cs) => live e (h.partition.mem_iff.mp i)
  have x := (ring_total h.active (fun e i => all e (List.mem_append_left _ i))).1
  have c : volumeOf (cover cs) = (cover cs).length := by
    unfold volumeOf
    rw [List.filter_eq_self.mpr (fun e i => all e (List.mem_append_right _ i))]
  have j := h.partition.length_eq
  rw [List.length_append] at j
  have one (a : Piece) (i : a ∈ S) (e : a.s = a.d) : work a = 1 := by
    obtain ⟨l,b,z,w,d,_⟩ := cut (h.active a i)
    unfold work
    rw [z]
    cases l with
    | nil =>
      have k : b ∈ paths S := List.mem_flatten.mpr ⟨_,List.mem_map_of_mem i,by simp [z]⟩
      have t := h.partition.mem_iff.mp (List.mem_append_left _ k)
      have f : a.s = b.src := w
      exact False.elim (v.moved b t (live b t) (f.symm.trans (e.trans d.symm)))
    | cons => simp
  have bound (T : Pieces) (sub : T ⊆ S) : T.length ≤ sigma T + (residual T).length := by
    induction T with
    | nil => simp
    | cons a l ih =>
      specialize ih (fun _ k => sub (List.mem_cons_of_mem _ k))
      rw [List.length_cons,sigma]
      by_cases z : a.s = a.d
      · rw [one a (sub (List.mem_cons_self ..)) z]
        have t : residual (a::l) = residual l := by simp [residual,endpoint,z]
        rw [t]; omega
      · have t : residual (a::l) = endpoint a :: residual l := by simp [residual,endpoint,z]
        rw [t,List.length_cons]; omega
  have low := bound S (fun _ i => i)
  rw [stageEdges,vol_append,c]
  omega

theorem managed_lower {K m u st total Q} (v : Valid I) (live : RealOnly I)
    (h : Execute K I m u st total Q) : I.length ≤ st.managed := by
  induction h with
  | @final S D cs I m tr _ =>
    rw [(snapshot_core v (lemma1_rows v tr).1 m).2]
    simp [volumeOf,List.filter_eq_self.mpr live]
  | reuse ss tr p _ _ ih =>
    have inv := reorder (lemma1_rows v tr).1 p
    exact Nat.le_trans (charged v live inv) (Nat.add_le_add_left
      (ih (residual_valid inv.balance (unique_starts v inv)) (residual_live _)) _)
end Cycle.Six
