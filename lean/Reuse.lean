import Rotation
namespace Cycle.Six
variable {I : ES} {S D : Pieces} {cs : List Call} {m r u : RAM}

theorem map_unique {α β} {f : α → β} {l : List α} (n : (l.map f).Nodup)
    {a b : α} (i : a ∈ l) (j : b ∈ l) (e : f a = f b) : a = b := by
  induction l with
  | nil => contradiction
  | cons c l ih =>
    obtain ⟨ne,t⟩ := List.nodup_cons.mp n
    rcases List.mem_cons.mp i with rfl|ii <;> rcases List.mem_cons.mp j with rfl|jj
    · rfl
    · exact False.elim (ne (e.symm ▸ List.mem_map_of_mem jj))
    · exact False.elim (ne (e ▸ List.mem_map_of_mem ii))
    · exact ih t ii jj

theorem transfer (h : Invariant I S cs) (nd : (starts S).Nodup)
    (eff : Effect (residual S) r u) {a : Piece} (i : a ∈ S) :
    u.data a.d = r.data a.s := by
  by_cases z : a.s = a.d
  · rw [z]
    apply eff.miss
    intro bad
    obtain ⟨e,j,eq⟩ := List.mem_map.mp bad
    obtain ⟨j,n⟩ := List.mem_filter.mp j
    obtain ⟨b,k,rfl⟩ := List.mem_map.mp j
    have t : b = a := map_unique (f:=Piece.d) (h.balance.nodup_iff.mp nd) k i eq
    subst b
    exact (of_decide_eq_true n) z
  · exact eff.hit (endpoint a) (List.mem_filter.mpr
      ⟨List.mem_map_of_mem i,decide_eq_true z⟩)

theorem inside_edge {a : Piece} {e : Edge} {l : ES}
    (w : Walk a.s l e.src) (z : a.es = l ++ [e]) {b} (j : b ∈ l) :
    b.dst ∈ (srcs a.es).tail := by
  have p := ends w
  rw [z]
  cases l with
  | nil => contradiction
  | cons c t =>
    have k := w.1
    change (a.s :: dsts (c::t)).Perm (e.src :: c.src :: srcs t) at p
    rw [← k] at p
    have q := (p.trans (List.Perm.swap _ _ _)).cons_inv
    have h := q.mem_iff.mp (show b.dst ∈ dsts (c::t) from List.mem_map_of_mem j)
    simp only [srcs,List.map_append,List.map_cons,List.cons_append,List.tail_cons,List.map_nil,List.mem_append,List.mem_singleton]
    exact (List.mem_cons.mp h).symm

theorem stage_correct (v : Valid I) (live : RealOnly I) (h : Invariant I S cs)
    (next : Effect (residual S) (stage S cs m) u) : Effect I m u := by
  obtain ⟨eff,p⟩ := stage_ok v h m
  have part : (starts S ++ insides S ++ srcs (cover cs)).Perm (srcs I) := by
    apply List.Perm.trans _ (h.partition.map Edge.src)
    rw [List.map_append]
    exact (source_partition h.active).symm.append_right _
  obtain ⟨n,_,dis⟩ := disjoint_parts (part.nodup_iff.mpr v.once)
  obtain ⟨sn,_,inner⟩ := disjoint_parts n
  have rv := residual_valid h.balance sn
  have safe (x) (j : x ∈ dsts (residual S)) : x ∈ starts S :=
    residual_src (rv.perm.mem_iff.mpr j)
  have done (b : Edge) (j : b ∈ stageEdges S cs) (out : b.dst ∉ starts S) :
      u.data b.dst = value m b := by
    rw [next.miss _ (fun i => out (safe _ i)),eff.hit _ j]
  constructor
  · intro b i
    rcases List.mem_append.mp (h.partition.mem_iff.mpr i) with j|j
    · obtain ⟨es,k,hb⟩ := List.mem_flatten.mp j
      obtain ⟨a,ia,rfl⟩ := List.mem_map.mp k
      obtain ⟨l,e,z,w,ed,rr⟩ := cut (h.active a ia)
      have incl (f) (hf : f ∈ ring a) : f ∈ stageEdges S cs :=
        List.mem_append_left _ (List.mem_flatten.mpr ⟨_,List.mem_map_of_mem ia,hf⟩)
      rw [z] at hb
      rcases List.mem_append.mp hb with j|j
      · apply done _ (incl _ (by rw [rr]; exact List.mem_cons_of_mem _ j))
        exact fun t => inner _ t (List.mem_flatten.mpr
          ⟨_,List.mem_map_of_mem ia,inside_edge w z j⟩)
      · obtain rfl := List.mem_singleton.mp j
        rw [ed,transfer h sn next ia]
        have zc := eff.hit _ (incl (closing a.s l b) (by rw [rr]; simp))
        change (stage S cs m).data a.s = _ at zc
        rw [zc]
        cases l with
        | nil =>
          have eq : a.s = b.src := w
          simp [value,closing,live b i,eq]
        | cons => simp [value,closing,live b i]
    · apply done _ (List.mem_append_right _ j)
      intro a
      have bc := (batch_effect h.cycles (by
        have e := (h.partition.map Edge.dst).nodup_iff.mpr (v.perm.nodup_iff.mp v.once)
        rw [List.map_append] at e
        exact (disjoint_parts e).2.1) m).1
      exact dis _ (List.mem_append_left _ a) (bc.mem_iff.mp (List.mem_map_of_mem j))
  · intro x hx
    have ns : x ∉ srcs I := fun i => hx (v.perm.mem_iff.mp i)
    rw [next.miss,eff.miss _ (fun j => ns (p.mem_iff.mp j))]
    exact fun i => ns (part.mem_iff.mp (List.mem_append_left _ (List.mem_append_left _ (safe x i))))

theorem reorder {T : Pieces} (h : Invariant I S cs) (p : S.Perm T) :
    Invariant I T cs :=
  ⟨fun a i => h.active a (p.mem_iff.mpr i),h.cycles,
    (p.map Piece.s).symm.trans (h.balance.trans (p.map Piece.d)),
    ((p.map Piece.es).flatten.symm.append_right _).trans h.partition⟩

theorem unique_starts (v : Valid I) (h : Invariant I S cs) : (starts S).Nodup := by
  have n := (h.partition.map Edge.src).nodup_iff.mpr v.once
  rw [List.map_append] at n
  exact (disjoint_parts ((source_partition h.active).nodup_iff.mp (disjoint_parts n).1)).1

theorem stage_cost (h : Invariant I S cs) (live : RealOnly I) :
    volumeOf (stageEdges S cs) + (residual S).length ≤ I.length + sigma S ∧
    sigma S + (residual S).length ≤ I.length := by
  have all := fun e (i : e ∈ paths S ++ cover cs) => live e (h.partition.mem_iff.mp i)
  obtain ⟨a,b⟩ := ring_total h.active (fun e i => all e (List.mem_append_left _ i))
  have c : volumeOf (cover cs) = (cover cs).length := by
    unfold volumeOf
    rw [List.filter_eq_self.mpr (fun e i => all e (List.mem_append_right _ i))]
  have j := h.partition.length_eq
  rw [List.length_append] at j
  have d := residual_size S
  unfold stageEdges
  rw [vol_append,c]
  omega

theorem sigma_perm {T : Pieces} (p : S.Perm T) : sigma S = sigma T := by
  induction p with
  | nil => rfl
  | cons _ _ ih => simp [sigma,ih]
  | swap => simp [sigma,Nat.add_left_comm]
  | trans _ _ h j => exact h.trans j

-- Any two orders have the same observable managed result.
theorem independence {T : Pieces} (v : Valid I) (h : Invariant I S cs)
    (p : S.Perm T) (m : RAM) :
    (stage S cs m).data = (stage T cs m).data ∧ sigma S = sigma T := by
  have a := (stage_ok v h m).1
  have b := (stage_ok v (reorder h p) m).1.permute
    ((p.map ring).flatten.symm.append_right _)
  refine ⟨?_,sigma_perm p⟩
  funext x
  by_cases hx : x ∈ dsts (stageEdges S cs)
  · obtain ⟨e,i,rfl⟩ := List.mem_map.mp hx
    exact (a.hit e i).trans (b.hit e i).symm
  · exact (a.miss x hx).trans (b.miss x hx).symm

theorem disjoint_lanes {A B : Pieces} (v : Valid I) (h : Invariant I S cs)
    (p : S.Perm (A++B)) :
    ∀ x ∈ srcs (paths A), x ∉ srcs (paths B) := by
  have n := ((reorder h p).partition.map Edge.src).nodup_iff.mpr v.once
  rw [List.map_append] at n
  have t := (disjoint_parts n).1
  rw [show paths (A++B) = paths A ++ paths B by simp [paths],List.map_append] at t
  exact (disjoint_parts t).2.2

end Cycle.Six
