import Reuse
namespace Cycle.Six
abbrev Slices := List Pieces

-- A slice saves all its tail operands before issuing the first store.
-- Singleton paths contribute no slot. Option tags are control metadata.
def slot (a : Piece) (m : RAM) : Option Nat :=
  match ring a with
  | [] => none
  | e::_ => if e.live then some (m.data e.src) else none

def unpack (a : Piece) (x : Option Nat) (m : RAM) : RAM :=
  match ring a with
  | [] => m
  | e::l => store (back l {m with tmp := x.getD m.tmp}) e (x.getD 0)

def buffer (S : Pieces) (m : RAM) := S.map (fun a => slot a m)
def slots (S : Pieces) (m : RAM) := ((buffer S m).filterMap id).length

def drain : Pieces → List (Option Nat) → RAM → RAM
  | a::l,x::xs,m => drain l xs (unpack a x m)
  | _,_,m => m

def sliced : Slices → RAM → RAM
  | [],m => m
  | s::ss,m => sliced ss (drain s (buffer s m) m)

def peak : Slices → Nat
  | [] => 0
  | s::ss => max (sigma s) (peak ss)
def traffic : Slices → Nat
  | [] => 0
  | s::ss => sigma s + traffic ss

variable {S : Pieces} {ss : Slices}
theorem slots_count (g : ∀ a ∈ S, a.ok) (m) : slots S m = sigma S := by
  induction S with
  | nil => rfl
  | cons a l ih =>
    obtain ⟨t,e,z,_,_,r⟩ := cut (g a (by simp))
    specialize ih (fun b i => g b (by simp [i]))
    unfold slots buffer at *
    rw [sigma,List.map_cons,List.filterMap_cons]
    simp [slot] at ih
    cases t <;> simp [slot,r,closing,work,z,ih,Nat.add_comm] <;> split <;> omega

theorem unpack_eq (a m) : unpack a (slot a m) m = rotateOne a m := by
  unfold unpack slot rotateOne
  cases ring a with
  | nil => rfl
  | cons e l =>
    cases z : e.live
    · simp [closeAt,store,z]
    · simp [closeAt,store,z,back_tmp]

theorem drain_eq (g : ∀ a ∈ S, a.ok) (n : (dsts (rings S)).Nodup) (m) :
    drain S (buffer S m) m = rotations S m := by
  induction S generalizing m with
  | nil => rfl
  | cons a l ih =>
    have gl := fun b (i : b ∈ l) => g b (by simp [i])
    have d : (dsts (ring a) ++ dsts (rings l)).Nodup := by simpa [rings,dsts] using n
    obtain ⟨x,y,dis⟩ := disjoint_parts d
    have same : buffer l m = buffer l (rotateOne a m) := by
      apply List.map_congr_left
      intro b i
      have eff := one (g a (by simp)) x m
      unfold slot
      cases eq : ring b with
      | nil => rfl
      | cons e t =>
        have k : e ∈ rings l := List.mem_flatten.mpr
          ⟨ring b,List.mem_map_of_mem i,by simp [eq]⟩
        have j := (ring_perm gl).2.mem_iff.mpr (show e.src ∈ srcs (rings l) from List.mem_map_of_mem k)
        dsimp only
        rw [eff.miss _ (fun h => dis _ h j)]
    change drain l (buffer l m) (unpack a (slot a m) m) = _
    rw [unpack_eq,same,ih gl y]
    rfl

theorem sliced_eq (g : ∀ a ∈ ss.flatten, a.ok)
    (n : (dsts (rings ss.flatten)).Nodup) (m) :
    sliced ss m = rotations ss.flatten m := by
  have app (x y : Pieces) (r) : rotations (x++y) r = rotations y (rotations x r) := by
    induction x generalizing r <;> simp_all only [List.nil_append,List.cons_append,rotations]
  induction ss generalizing m with
  | nil => rfl
  | cons s ss ih =>
    have d : (dsts (rings s) ++ dsts (rings ss.flatten)).Nodup := by simpa [rings,dsts] using n
    obtain ⟨x,y,_⟩ := disjoint_parts d
    simp only [List.flatten_cons,List.forall_mem_append] at g
    rw [sliced,drain_eq g.1 x,ih g.2 y,List.flatten_cons,app]

theorem traffic_eq (ss : Slices) : traffic ss = sigma ss.flatten := by
  have app (x y : Pieces) : sigma (x++y) = sigma x + sigma y := by
    induction x <;> simp_all [sigma,Nat.add_assoc]
  induction ss <;> simp_all [traffic,sigma,app]

theorem fits {K : Nat} (h : ∀ s ∈ ss, s.length ≤ K) : peak ss ≤ K := by
  have oneBound (s : Pieces) : sigma s ≤ s.length := by
    induction s with
    | nil => exact Nat.le_refl _
    | cons a l ih => rw [sigma,work,List.length_cons]; split <;> omega
  induction ss with
  | nil => exact Nat.zero_le _
  | cons s ss ih =>
    exact Nat.max_le.mpr ⟨Nat.le_trans (oneBound s) (h s (by simp)),ih (fun a i => h a (by simp [i]))⟩
end Cycle.Six
