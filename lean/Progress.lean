import Guarantees
namespace Cycle
variable {S D : Pieces} {I : ES} {cs : List Call}

theorem lastPiece (h : S ≠ []) : ∃ a l, S = l ++ [a] := by
  induction S with
  | nil => contradiction
  | cons a s ih =>
    by_cases e : s = []
    · exact ⟨a,[],by simp [e]⟩
    obtain ⟨b,l,rfl⟩ := ih e
    exact ⟨b,a::l,rfl⟩

-- A fallback representation establishes progress independently of
-- compression. The compiler theorem works for *any* equivalent encoding.
theorem encode (es : ES) (h : es ≠ []) : ∃ p, expand p 0 = es := by
  induction es with
  | nil => contradiction
  | cons e es ih =>
    let a := Path.leaf e.live e.src e.dst
    have ha : expand a 0 = [e] := by simp [a,expand]
    by_cases z : es = []
    · exact ⟨a,by rw [ha,z]⟩
    obtain ⟨p,hp⟩ := ih z
    exact ⟨.cat a p,by rw [expand,ha,hp]; rfl⟩

-- On an arbitrary nonempty valid state there is an allowed unit step
-- at the right end, keeping the old emissions as a suffix.
theorem progress (v : Valid I) (h : Trace I S D cs) (ne : S ≠ []) :
    ∃ S' D' more, Trace I S' D' (more++cs) ∧ S'.length < S.length := by
  have r := rows_ok h
  have de : D ≠ [] := fun e => ne (r.same.trans (e ▸ List.Perm.refl _)).eq_nil
  obtain ⟨b,ls,rfl⟩ := lastPiece ne
  obtain ⟨a,ds,rfl⟩ := lastPiece de
  by_cases e : b = a
  · subst b
    have ok := (basic r.steps v.perm).active a (by simp)
    obtain ⟨p,q⟩ := encode a.es ok.1
    refine ⟨ls,ds,[⟨p,0⟩],Trace.emit (a:=[a]) h ?_ (by simp),by simp⟩
    simp [Call.es,q]
  · have ia : a ∈ ls := by
      have t := r.same.mem_iff.mpr (show a ∈ ds++[a] by simp)
      simpa [Ne.symm e] using t
    have ib : b ∈ ds := by
      have t := r.same.mem_iff.mp (show b ∈ ls++[b] by simp)
      simpa [e] using t
    obtain ⟨l,w,rfl⟩ := List.mem_iff_append.mp ia
    obtain ⟨u,z,rfl⟩ := List.mem_iff_append.mp ib
    have hh : Trace I (l++[a]++w++[b]) (u++[b]++z++[a]) cs := by
      simpa [List.append_assoc] using h
    exact ⟨_,_,[],Trace.splice (l:=l) (a:=[a]) (r:=w) (b:=[b]) (u:=u) (w:=z)
      hh rfl (by simp),by simp [List.length_append]⟩

theorem finishable (v : Valid I) (h : Trace I S D cs) :
    ∃ more, Trace I [] [] (more++cs) := by
  induction n : S.length using Nat.strongRecOn generalizing S D cs with
  | ind n ih =>
    by_cases ne : S = []
    · subst S
      have := (rows_ok h).same.symm.eq_nil
      subst D
      exact ⟨[],h⟩
    obtain ⟨S',D',more,t,smaller⟩ := progress v h ne
    obtain ⟨extra,q⟩ := ih S'.length (by omega) t rfl
    exact ⟨extra++more,by simpa [List.append_assoc] using q⟩

end Cycle
#print axioms Cycle.finishable
