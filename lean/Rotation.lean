import Snapshot
namespace Cycle.Six
def RealOnly (I : ES) := ∀ e ∈ I, e.live = true

-- One Piece is one transfer unit of a possibly wider interval.
-- A singleton is represented by a disabled self-edge (zero stores).
def closing (s : Int) (l : ES) (e : Edge) : Edge := ⟨e.src,s,!l.isEmpty⟩
def ring (a : Piece) : ES :=
  match a.es.reverse with
  | [] => []
  | e::rs => closing a.s rs.reverse e :: rs.reverse
def rotateOne (a : Piece) (m : RAM) :=
  match ring a with
  | [] => m
  | e::l => closeAt e l m
def work (a : Piece) := if 2 ≤ a.es.length then 1 else 0
def endpoint (a : Piece) : Edge := ⟨a.s,a.d,true⟩
def rings (S : Pieces) := (S.map ring).flatten
def residual (S : Pieces) := (S.map endpoint).filter (fun e => decide (e.src ≠ e.dst))
def sigma : Pieces → Nat
  | [] => 0
  | a::l => work a + sigma l
def rotations : Pieces → RAM → RAM
  | [],m => m
  | a::l,m => rotations l (rotateOne a m)

variable {a : Piece} {S : Pieces} {I : ES} {cs : List Call}
theorem cut (ok : a.ok) : ∃ l e, a.es = l ++ [e] ∧ Walk a.s l e.src ∧
    e.dst = a.d ∧ ring a = closing a.s l e :: l := by
  obtain ⟨nz,w⟩ := ok
  cases eq : a.es.reverse with
  | nil => simp at eq; contradiction
  | cons e rs =>
    have h : a.es = rs.reverse ++ [e] := by
      simpa using congrArg List.reverse eq
    rw [h] at w
    obtain ⟨u,p,q⟩ := walk_append.mp w
    exact ⟨_,e,h,q.1 ▸ p,q.2,by simp [ring,eq]⟩

theorem ring_info (ok : a.ok) : closed (ring a) ∧
    (srcs (ring a)).Perm (srcs a.es) ∧ (dsts (ring a)).Perm (srcs a.es) := by
  obtain ⟨l,e,h,w,_,r⟩ := cut ok
  have c : closed (ring a) := by rw [r]; exact ⟨e.src,rfl,w⟩
  have p : (srcs (ring a)).Perm (srcs a.es) := by
    rw [r,h]
    simp only [srcs,List.map_append,List.map_cons,List.map_nil,closing]
    exact List.perm_append_comm (l₁:=[e.src])
  exact ⟨c,p,(closed_perm c).trans p⟩

theorem ring_cost (ok : a.ok) (live : RealOnly a.es) :
    volumeOf (ring a) + 1 = a.es.length + work a ∧
    1 + work a ≤ a.es.length := by
  obtain ⟨l,e,h,_,_,r⟩ := cut ok
  rw [h] at live
  have f := List.filter_eq_self.mpr (show ∀ b ∈ l, b.live = true from
    fun b i => live b (List.mem_append_left _ i))
  unfold work volumeOf
  rw [r,h,List.filter_cons,f]
  cases l <;> simp [closing] <;> omega

theorem one (ok : a.ok) (n : (dsts (ring a)).Nodup) (m : RAM) :
    Effect (ring a) m (rotateOne a m) := by
  have c := (ring_info ok).1
  unfold rotateOne
  obtain ⟨l,e,_,_,_,r⟩ := cut ok
  rw [r] at c n ⊢
  exact close_effect c n m

theorem ring_perm (good : ∀ a ∈ S, a.ok) :
    (dsts (rings S)).Perm (srcs (paths S)) ∧
    (dsts (rings S)).Perm (srcs (rings S)) := by
  induction S with
  | nil => exact ⟨.refl _,.refl _⟩
  | cons a l ih =>
    obtain ⟨p,q⟩ := ih (fun b i => good b (by simp [i]))
    obtain ⟨c,_,t⟩ := ring_info (good a (by simp))
    simpa [rings,paths,srcs,dsts] using And.intro (t.append p) ((closed_perm c).append q)

theorem rotate_effect (good : ∀ a ∈ S, a.ok) (nd : (dsts (rings S)).Nodup)
    (m : RAM) : Effect (rings S) m (rotations S m) := by
  induction S generalizing m with
  | nil => exact ⟨by simp [rings],fun _ _ => rfl⟩
  | cons a l ih =>
    have g := fun b (i : b ∈ l) => good b (by simp [i])
    have d : (dsts (ring a) ++ dsts (rings l)).Nodup := by simpa [rings,dsts] using nd
    obtain ⟨x,y,_⟩ := disjoint_parts d
    exact then_effect (one (good a (by simp)) x m) (ih g y _) nd (ring_perm g).2

theorem ring_total (good : ∀ a ∈ S, a.ok) (live : RealOnly (paths S)) :
    volumeOf (rings S) + S.length = (paths S).length + sigma S ∧
    S.length + sigma S ≤ (paths S).length := by
  induction S with
  | nil => simp [rings,paths,sigma,volumeOf]
  | cons a l ih =>
    change RealOnly (a.es ++ paths l) at live
    obtain ⟨h,j⟩ := ih (fun b i => good b (by simp [i]))
      (fun b i => live b (List.mem_append_right _ i))
    obtain ⟨x,y⟩ := ring_cost (good a (by simp)) (fun b i => live b (List.mem_append_left _ i))
    rw [show rings (a::l) = ring a ++ rings l from rfl,
      show paths (a::l) = a.es ++ paths l from rfl,vol_append,List.length_append,List.length_cons,sigma]
    omega

theorem residual_size (S : Pieces) : (residual S).length ≤ S.length := by
  exact Nat.le_trans List.filter_sublist.length_le (by simp)

theorem residual_src {x} (h : x ∈ srcs (residual S)) : x ∈ starts S := by
  obtain ⟨e,j,rfl⟩ := List.mem_map.mp h
  obtain ⟨a,i,rfl⟩ := List.mem_map.mp (List.mem_filter.mp j).1
  exact List.mem_map_of_mem i

theorem residual_live (S) : RealOnly (residual S) := by
  intro e j
  obtain ⟨a,_,rfl⟩ := List.mem_map.mp (List.mem_filter.mp j).1
  rfl

theorem residual_valid (bal : (starts S).Perm (stops S)) (n : (starts S).Nodup) :
    Valid (residual S) := by
  have split (l : ES) :
      (srcs (l.filter (fun e => decide (e.src ≠ e.dst))) ++
       srcs (l.filter (fun e => decide (e.src = e.dst)))).Perm (srcs l) ∧
      (dsts (l.filter (fun e => decide (e.src ≠ e.dst))) ++
       srcs (l.filter (fun e => decide (e.src = e.dst)))).Perm (dsts l) := by
    induction l with
    | nil => exact ⟨.refl _,.refl _⟩
    | cons a l ih =>
      by_cases z : a.src = a.dst
      · simp only [List.filter_cons,z,ne_eq,not_true_eq_false,decide_false,decide_true,
          Bool.false_eq_true,if_false,if_true,srcs,dsts,List.map_cons]
        exact ⟨List.perm_middle.trans (ih.1.cons _),List.perm_middle.trans (ih.2.cons _)⟩
      · simp only [List.filter_cons,z,ne_eq,not_false_eq_true,decide_false,decide_true,
          Bool.false_eq_true,if_false,if_true,srcs,dsts,List.map_cons,List.cons_append]
        exact ⟨ih.1.cons _,ih.2.cons _⟩
  have s : srcs (S.map endpoint) = starts S := by simp [srcs,starts,Function.comp_def,endpoint]
  have d : dsts (S.map endpoint) = stops S := by simp [dsts,stops,Function.comp_def,endpoint]
  obtain ⟨p,q⟩ := split (S.map endpoint)
  rw [s] at p
  rw [d] at q
  have cancel {x y t : List Int} (h : (x++t).Perm (y++t)) : x.Perm y := by
    have j := List.perm_append_comm.trans (h.trans List.perm_append_comm)
    clear h
    induction t with
    | nil => exact j
    | cons _ _ ih => exact ih j.cons_inv
  exact ⟨cancel (p.trans (bal.trans q.symm)),(disjoint_parts (p.nodup_iff.mpr n)).1,
    fun _ i _ => of_decide_eq_true (List.mem_filter.mp i).2⟩

-- Global stage writes: the closed rotations, then the already emitted cycles.
def stageEdges (S cs) := rings S ++ cover cs
def stage (S cs m) := batchRun cs (rotations S m)
theorem stage_ok (v : Valid I) (h : Invariant I S cs) (m : RAM) :
    Effect (stageEdges S cs) m (stage S cs m) ∧
    (dsts (stageEdges S cs)).Perm (srcs I) := by
  have cp := (batch_effect h.cycles (by
    have d := (h.partition.map Edge.dst).nodup_iff.mpr (v.perm.nodup_iff.mp v.once)
    rw [List.map_append] at d
    exact (disjoint_parts d).2.1) (rotations S m))
  have p : (dsts (stageEdges S cs)).Perm (srcs I) := by
    apply List.Perm.trans _ (h.partition.map Edge.src)
    simpa [stageEdges,dsts,srcs] using ((ring_perm h.active).1.append cp.1)
  have n := p.nodup_iff.mpr v.once
  have a : (dsts (rings S) ++ dsts (cover cs)).Nodup := by simpa [stageEdges,dsts] using n
  exact ⟨then_effect (rotate_effect h.active (disjoint_parts a).1 m) cp.2 n cp.1,p⟩
end Cycle.Six
