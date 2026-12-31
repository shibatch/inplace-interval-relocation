import Tile
namespace Cycle.Seven.Tile.Tile
variable (t : Tile)

theorem away {j x} (ok : t.Safe) (h : j < t.k) (nz : j ≠ 0)
    (b : t.band j x) : ¬ region (t.base 0+t.stride) t.len x := by
  have a := ok.1 j h 0 (by have := t.chain; omega) nz x b
  have f := ok.2 j h nz x b
  unfold band region at a
  unfold far region at f
  unfold stride region
  cases e : t.neg <;> simp only [e,if_true,Bool.false_eq_true,if_false] at * <;> omega

theorem far_out {x} (b : t.band 0 x) : ¬ t.far x := by
  unfold band region at b
  unfold far region
  split <;> omega

theorem last_read {u x} (hu : u < t.b)
    (r : region (t.base 0+t.stride+(t.index u*t.w : Nat)) t.w x) :
    (u+1 < t.b ∧ t.cell 0 (u+1) x) ∨ t.far x := by
  by_cases h : u+1 < t.b
  · left
    refine ⟨h,?_⟩
    rw [cell,t.next h,start,show t.base 0 + (t.index u*t.w : Nat) + t.stride =
      t.base 0+t.stride+(t.index u*t.w : Nat) by omega]
    exact r
  · right
    unfold far
    have e : t.b = u+1 := by omega
    cases z : t.neg <;> simp [stride,index,len,e,z,Nat.succ_mul,Int.add_assoc,
      Int.add_left_comm,Int.add_comm,Int.sub_eq_add_neg] at r ⊢ <;> exact r

theorem narrow_safe (ok : t.Safe) {i j u l : Nat}
    (hi : i < t.b) (hj : j < t.k) (hu : u < t.b) (hl : l < t.k)
    (ord : i < u ∨ i = u ∧ j < l) :
    Before (t.narrow i j) (t.narrow u l) := by
  intro x h
  change t.cell j i x at h
  have z := t.sub hi h
  have sep (a : Nat) (ha : a < t.k) (ord' : i < u ∨ j < a) : ¬ t.cell a u x := by
    intro q
    by_cases e : j = a
    · subst a
      have := t.unique hi hu h q
      omega
    · exact ok.1 j hj a ha e x z (t.sub hu q)
  refine ⟨sep l hl (by omega),?_⟩
  simp only [source,narrow,operand]
  split
  · rename_i f
    exact sep _ f (by omega)
  · intro r
    rcases t.last_read hu r with ⟨a,b⟩|far
    · by_cases eq : j = 0
      · subst j
        have := t.unique hi a h b
        omega
      · exact ok.1 j hj 0 (by omega) eq x z (t.sub a b)
    · by_cases eq : j = 0
      · subst j; exact t.far_out z far
      · exact ok.2 j hj eq x z far

theorem scalar_safe (ok : t.Safe) : t.scalar.Pairwise Before := by
  rw [scalar,List.pairwise_flatMap]
  constructor
  · intro i hi
    rw [List.pairwise_map,List.pairwise_iff_getElem]
    intro j l a b f
    simp only [List.getElem_range]
    exact t.narrow_safe ok (List.mem_range.mp hi) (by simpa using a)
      (List.mem_range.mp hi) (by simpa using b) (.inr ⟨rfl,f⟩)
  · rw [List.pairwise_iff_getElem]
    intro i u hi hu lt x hx y hy
    obtain ⟨j,hj,rfl⟩ := List.mem_map.mp hx
    obtain ⟨l,hl,rfl⟩ := List.mem_map.mp hy
    simp only [List.getElem_range]
    exact t.narrow_safe ok (by simpa using hi) (List.mem_range.mp hj)
      (by simpa using hu) (List.mem_range.mp hl) (.inl lt)

theorem wide_safe (ok : t.Safe) : t.middle.Pairwise Before := by
  rw [middle,List.pairwise_map,List.pairwise_iff_getElem]
  intro j l a b f
  simp only [List.getElem_range]
  simp only [List.length_range] at a b
  intro x h
  change t.band (j+1) x at h
  have m := ok.1 (j+1) (by omega) (l+1) (by omega) (by omega) x h
  refine ⟨m,?_⟩
  simp only [source,wide,operand]
  split
  · exact ok.1 _ (by omega) _ (by omega) (by omega) x h
  · exact t.away ok (by omega) (by omega) h
end Cycle.Seven.Tile.Tile
