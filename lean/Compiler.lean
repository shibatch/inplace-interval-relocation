import Memory
namespace Cycle
def implements (b : Code) (x : Int) (es : ES) :=
  ∀ m, (run b x m).mem = back es m

theorem seq_ok {a b x l r} (p : implements a x l) (q : implements b x r) :
    implements (.seq a b) x (r++l) := by
  intro m
  simp only [run,wrap,followed,p m,q _,back_append]

theorem once_ok {b x o es} (p : implements b (x+o) es) :
    implements (.loop 1 o 0 b) x es := by
  intro m
  exact p m

theorem rev_loop {a : Code} {f : Int → ES} (h : ∀ y, implements a y (f y))
    (n : Nat) (x t : Int) (m : RAM) :
    (iterate (run a) (-t) n (x+n*t-t) m).mem = back (copies f x t n) m := by
  induction n generalizing m with
  | zero => rfl
  | succ n ih =>
    simp only [iterate, followed, copies, back_append, Int.natCast_succ, Int.add_mul, Int.one_mul]
    rw [show x+(n*t+t)-t = x+n*t by omega, show x+n*t+ -t = x+n*t-t by omega,
      ih, h _ _]

theorem full_ok (p x) : implements (full p) x (expand p x) := by
  induction p generalizing x with
  | leaf r s d => intro m; cases r <;> simp [expand,full,run,back,store]
  | cat a b ia ib => exact seq_ok (ib x) (ia x)
  | rep a k o t ih =>
    intro m
    have h := rev_loop ih (k+1) (x+o) t m
    simp only [Int.natCast_succ, Int.add_mul, Int.one_mul] at h
    rw [show x+o+(k*t+t)-t = x+(o+k*t) by omega] at h
    exact h

def pivot (c : Cut) (x : Int) := Edge.mk (x+c.src) (x+c.dst) c.isReal

-- Strengthen the cut lemma to exact, ordered forward ranges, including
-- the actual addresses in a slice and its cut edge.
theorem split_ok (p x) :
    ∃ l r, expand p x = l ++ pivot (split p) x :: r ∧
      implements (split p).pre x l ∧ implements (split p).post x r ∧
      ((split p).isReal = true → l = []) := by
  induction p generalizing x with
  | leaf r s d => exact ⟨[],[],rfl,fun _ => rfl,fun _ => rfl,fun _ => rfl⟩
  | cat a b ia ib =>
    simp only [expand, split]
    split
    · rename_i h
      obtain ⟨l,r,e,p,q,_⟩ := ib x
      refine ⟨expand a x ++ l,r,?_,seq_ok p (full_ok a x),q,?_⟩
      · simp only [e,List.append_assoc,pivot]
      · simp only [Bool.and_eq_true, Bool.not_eq_true'] at h
        simp [(split_exact b).1, h.2]
    · obtain ⟨l,r,e,p,q,z⟩ := ia x
      refine ⟨l,r ++ expand b x,?_,p,seq_ok (full_ok b x) q,z⟩
      simp only [e,List.append_assoc,List.cons_append,pivot]
  | rep a k o t ia =>
    obtain ⟨l,r,e,p,q,z⟩ := ia (x+o)
    have loopOk : implements (.loop k (o+k*t) (-t) (full a)) x
        (copies (expand a) (x+o+t) t k) := by
      intro m
      have h := rev_loop (full_ok a) k (x+o+t) t m
      rw [show x+o+t+k*t-t = x+(o+k*t) by omega] at h
      exact h
    refine ⟨l,r ++ copies (expand a) (x+o+t) t k,?_,once_ok p,
      seq_ok loopOk (once_ok q),z⟩
    rw [expand,copies_head,e]
    simp only [List.append_assoc,List.cons_append,pivot,split]
    rw [show x+o+(split a).src = x+((split a).src+o) by omega,
        show x+o+(split a).dst = x+((split a).dst+o) by omega]

theorem lane_effect (c : Call) (h : closed c.es) (nd : (dsts c.es).Nodup) (m) :
    Effect c.es m (run (lane c.path) c.base m).mem := by
  obtain ⟨l,r,e,p,q,z⟩ := split_ok c.path c.base
  let f := pivot (split c.path) c.base
  have eq : c.es = l ++ f::r := e
  rw [eq] at nd h ⊢
  have rot : (l ++ f::r).Perm (f::(r++l)) := List.perm_append_comm
  have main := (close_effect (e:=f) (es:=r++l) (rotate h) ((rot.map Edge.dst).nodup_iff.mp nd) m).permute rot.symm
  cases t : (split c.path).isReal with
  | false =>
    simpa only [lane,t,Bool.false_eq_true,if_false,run,wrap,followed,p _,q _,
      closeAt,store,f,pivot,back_append] using main
  | true =>
    specialize z t
    subst l
    simpa only [lane,t,if_true,run,wrap,followed,q _,closeAt,store,f,pivot,
      List.append_nil] using main
end Cycle
