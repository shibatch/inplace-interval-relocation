import Geometry
namespace Cycle.Seven.Tile.Tile
variable (t : Tile)

theorem scalar_hit (ok : t.Safe) (m : Data) {j x} (hj : j < t.k) (z : t.band j x) :
    applyList t.scalar m x = m (t.operand j + (x-t.base j)) := by
  obtain ⟨i,hi,c⟩ := t.locate z
  have h : t.narrow i j ∈ t.scalar := List.mem_flatMap.mpr
    ⟨i,List.mem_range.mpr hi,List.mem_map.mpr ⟨j,List.mem_range.mpr hj,rfl⟩⟩
  rw [hit _ _ _ h c] <;> first | exact t.scalar_safe ok | skip
  congr 1
  simp only [readAt,narrow,start]; omega

theorem blocked_hit (ok : t.Safe) (m : Memory) (temp : Int) {j x}
    (hj : j < t.k) (z : t.band j x) :
    (t.blocked temp m).data x = m.data (t.operand j + (x-t.base j)) := by
  simp only [blocked,restoreRange,saveRange]
  by_cases e : j = 0
  · subst j
    have k := t.chain
    unfold band region at z
    rw [if_pos z,if_pos (by omega),operand,if_pos (by omega),
      show temp+(x-t.base 0)-temp = x-t.base 0 by omega]
  · have ne := ok.1 _ hj 0 (by omega) e x z
    unfold band region at ne
    rw [if_neg ne]
    have p : t.wide j ∈ t.middle := List.mem_map.mpr
      ⟨j-1,List.mem_range.mpr (by omega),by simp [show j-1+1=j by omega]⟩
    exact hit (t.wide_safe ok) _ _ p z

theorem equivalent (ok : t.Safe) (temp : Int) (m : Memory) :
    (t.blocked temp m).data = applyList t.scalar m.data := by
  funext x
  by_cases q : ∃ j < t.k, t.band j x
  · obtain ⟨j,h,p⟩ := q
    exact (t.blocked_hit ok m temp h p).trans (t.scalar_hit ok m.data h p).symm
  · have no (j) (h : j < t.k) : ¬t.band j x := fun e => q ⟨j,h,e⟩
    have a := no 0 (by have := t.chain; omega)
    unfold band region at a
    simp only [blocked,restoreRange,saveRange,if_neg a]
    rw [miss,miss t.scalar]
    · intro e i
      obtain ⟨l,hl,v⟩ := List.mem_flatMap.mp i
      obtain ⟨j,hj,rfl⟩ := List.mem_map.mp v
      exact fun p => no j (List.mem_range.mp hj) (t.sub (List.mem_range.mp hl) p)
    · intro e i
      obtain ⟨j,hj,rfl⟩ := List.mem_map.mp i
      have := List.mem_range.mp hj
      exact no (j+1) (by omega)

theorem outside (temp : Int) (m : Memory) (x : Int) (h : ¬region temp t.len x) :
    (t.blocked temp m).scratch x = m.scratch x := by
  unfold region at h
  simp [blocked,saveRange,restoreRange,h]

def writesList : List Copy → Nat
  | [] => 0
  | a::l => a.w + writesList l

theorem writes_append (a b) :
    writesList (a++b) = writesList a + writesList b := by
  induction a <;> simp_all [writesList,Nat.add_assoc]

theorem accounting :
    t.scalar.length = t.b*t.k ∧ t.middle.length+2 = t.k+1 ∧
    writesList t.scalar = t.k*t.len ∧ writesList t.middle+t.len = t.k*t.len := by
  have row (i) (l : List Nat) :
      writesList (l.map (t.narrow i)) = l.length * t.w := by
    induction l with
    | nil => simp [writesList]
    | cons a l ih => simp [writesList,ih,Nat.succ_mul,narrow,Nat.add_comm]
  have m (l : List Nat) : writesList (l.map (fun j => t.wide (j+1))) = l.length*t.len := by
    induction l with
    | nil => simp [writesList]
    | cons a l ih => rw [List.map_cons,writesList,ih,List.length_cons,Nat.succ_mul,Nat.add_comm]; rfl
  have a (l : List Nat) :
      let ls := l.flatMap (fun i => (List.range t.k).map (t.narrow i))
      ls.length = l.length*t.k ∧ writesList ls = l.length*(t.k*t.w) := by
    induction l with
    | nil => simp [writesList]
    | cons i l ih =>
      simp only [List.flatMap_cons,List.length_append,writes_append,row,List.length_map,
        List.length_range,List.length_cons,Nat.succ_mul]
      simp only at ih
      omega
  have h := a (List.range t.b)
  simp only [List.length_range] at h
  have k := t.chain
  refine ⟨h.1,by simp [middle]; omega,?_,?_⟩
  · rw [scalar,h.2,len,Nat.mul_left_comm]
  · rw [middle,m,List.length_range,← Nat.succ_mul,show (t.k-1).succ=t.k by omega]
end Cycle.Seven.Tile.Tile
