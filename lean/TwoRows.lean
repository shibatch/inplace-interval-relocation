import Bridge
namespace Cycle.Plan

-- Rows are stored rightmost first. The scan returns the number of splices.
def scan (r : Nat) : RowList → Nat
  | [] => 0
  | a::l => if a.w < r then scan (r-a.w) l + 1 else 0

def front (q : Nat) : RowList → Prop
  | [] => True
  | a::_ => q ≤ a.w

theorem scan_stop (r l) (b : r ≤ span l) (p : 0 < r) (s w B u) :
    ∃ a t, (editAll s w B u l).drop (scan r l) = a::t ∧ residual r l ≤ a.w := by
  induction l generalizing r u with
  | nil => simp [span] at b; omega
  | cons a l ih =>
    simp only [span] at b
    simp only [scan,residual,editAll]
    split
    · simpa using ih (r-a.w) (by omega) (by omega) (u+a.w)
    · exact ⟨_,_,rfl,by rw [edit_width]; omega⟩

def splice (w : Label) (ls ys tail : RowList) :=
  let n := scan (rem w.w (span ls)) ls
  ys.drop n ++ ys.take n ++ ({w with w := left w.w ls} :: tail)

theorem stopped (w ls ys tail s) (pos : 0 < w.w) (b : 0 < span ls)
    (e : ys = editAll s w (span ls) 0 ls) :
    front (left w.w ls) (splice w ls ys tail) := by
  have m := Nat.mod_add_div (w.w-1) (span ls)
  rw [Nat.mul_comm (span ls)] at m
  have z := Nat.mod_lt (w.w-1) b
  obtain ⟨a,t,h,j⟩ := scan_stop (rem w.w (span ls)) ls
    (by unfold rem quotient; omega) (by unfold rem quotient; omega) s w (span ls) 0
  simp only [splice,e,h,List.cons_append,front]
  exact j

-- The same permutation transports old and updated occurrences to the
-- winning row. It cannot independently reorder the updated labels.
def transport (old new xs ys : RowList) : Prop :=
  ∃ pairs : List (Label × Label), pairs.Perm (old.zip new) ∧
    pairs.map Prod.fst = xs ∧ pairs.map Prod.snd = ys

theorem views {old new xs ys} (t : transport old new xs ys)
    (n : old.length = new.length) : xs.Perm old ∧ ys.Perm new := by
  obtain ⟨pairs,p,rfl,rfl⟩ := t
  have z : (old.zip new).map Prod.fst = old ∧ (old.zip new).map Prod.snd = new := by
    clear p
    induction old generalizing new with
    | nil => cases new <;> simp_all
    | cons a l ih =>
      cases new with
      | nil => simp at n
      | cons b t => simp at n; simp [(ih n).1,(ih n).2]
  exact ⟨z.1 ▸ p.map Prod.fst,z.2 ▸ p.map Prod.snd⟩

def orient (s : Bool) (x y : RowList) := if s then (x,y) else (y,x)
-- The two strict directions share the same transition. No previous
-- residual, phase count bound or front condition occurs in the rules.
inductive Schedule (input : RowList) :
    RowList × RowList → RowList → Nat → Nat → Nat → Prop where
  | start {x y} : x.Perm input → y.Perm input → Schedule input (x,y) [] 0 0 input.length
  | strict {s w a l t x y z i d P} :
    Schedule input (orient s (w::x) ((a::l) ++ w::t)) z i d P →
    a.w < w.w →
    transport ((a::l)++t) (editAll s w (span (a::l)) 0 (a::l) ++ t) x y →
    Schedule input (orient s ({w with w := left w.w (a::l)}::y)
      (splice w (a::l) (editAll s w (span (a::l)) 0 (a::l)) t))
      z (i+1) d (P + fresh w.w (span (a::l)) 0 (a::l))
  | tie {a b x y u v z i d P} :
    Schedule input (a::(x++b::y),b::(u++a::v)) z i d P → a.w = b.w →
    Schedule input (x++merge b a::y,u++merge b a::v) z i (d+1) (P+1)
  | emit {a x y z i d P} : Schedule input (a::x,a::y) z i d P →
    Schedule input (x,y) (a::z) i (d+1) (P+1)

variable {input x y z : RowList} {i d P L : Nat}
def Inv (input : RowList) (r : RowList × RowList) (z : RowList) (i d P : Nat) :=
  r.1.Perm r.2 ∧ ∃ q, Run input r.1 z q i d P ∧ front q r.1 ∧ front q r.2

theorem turn (s) : Inv input (orient s x y) z i d P ↔ Inv input (x,y) z i d P := by
  cases s
  · simp only [orient,Bool.false_eq_true,if_false,Inv]
    constructor <;> rintro ⟨p,q,r,h,j⟩ <;> exact ⟨p.symm,q,r.perm p,j,h⟩
  · exact Iff.rfl

theorem resetInv (o : ok L input) (b : bounded 1 input)
    (p : x.Perm y) (r : Run input x z 1 i d P) : Inv input (x,y) z i d P := by
  have f {l} (a : ok L l) : front 1 l := by
    cases l with
    | nil => trivial
    | cons h t => exact (a h (by simp)).1
  exact ⟨p,1,r,f (safe o b r).sizes,f (safe o b (r.perm p)).sizes⟩

theorem project (o : ok L input) (b : bounded 1 input) {rows}
    (r : Schedule input rows z i d P) : Inv input rows z i d P := by
  induction r with
  | start h j => exact resetInv o b (h.trans j.symm) (Run.init.perm h.symm)
  | emit _ ih =>
    obtain ⟨p,q,r,_,_⟩ := ih
    exact resetInv o b p.cons_inv r.emit
  | @tie a c x y u v z i d P _ e ih =>
    obtain ⟨p,q,r,_,_⟩ := ih
    change (a::(x++c::y)).Perm (c::(u++a::v)) at p
    have h : (a::(x++c::y)).Perm (c::a::(x++y)) :=
      (List.perm_middle.cons a).trans (List.Perm.swap _ _ _)
    have j := ((h.symm.trans p).trans (List.perm_middle.cons c)).cons_inv.cons_inv
    exact resetInv o b (List.perm_middle.trans
      ((j.cons _).trans List.perm_middle.symm))
      (((r.perm h).tie e.symm).perm List.perm_middle.symm)
  | @strict s w a l t x y z i d P _ lt tr ih =>
    obtain ⟨_,q,r,_,low⟩ := (turn s).mp ih
    change q ≤ a.w at low
    change Run input (w::x) z q i d P at r
    let ls := a::l
    let es := editAll s w (span ls) 0 ls
    have n : es.length = ls.length := by
      suffices ∀ (u : Nat) (xs : RowList), (editAll s w (span ls) u xs).length = xs.length from this _ _
      intro u xs
      induction xs generalizing u <;> simp_all only [editAll,List.length_cons]
    obtain ⟨p,j⟩ := views tr (by simp only [List.length_append]; rw [show (editAll s w (span (a::l)) 0 (a::l)).length = (a::l).length from n])
    have run := r.perm (p.cons w)
    have h := (safe o b run).sizes a (by simp)
    have step := Run.step (a:=a) (l:=l) (t:=t) s run low lt
    apply (turn s).mpr
    refine ⟨?_,_,step.perm (j.symm.cons _),Nat.le_refl _,stopped _ _ _ _ s (by omega) (by simp only [span]; omega) rfl⟩
    let k := scan (rem w.w (span ls)) ls
    have rot : es.Perm (es.drop k ++ es.take k) :=
      by exact (List.Perm.of_eq (List.take_append_drop k es).symm).trans List.perm_append_comm
    exact ((j.trans (rot.append_right t)).cons _).trans List.perm_middle.symm

theorem theorem2_rows {ms rows} (v : validWidths L (normalize ms))
    (r : Schedule (initLabels (normalize ms)) rows z i d P) :
    P ≤ 410 * ms.length * ms.length * bits L ∧
    (∀ a ∈ rows.1 ++ rows.2 ++ z, ∀ p, Below p a.p →
      ht p ≤ 1 + 85*ms.length*bits L) := by
  obtain ⟨o,b,_⟩ := completion v
  obtain ⟨perm,_,run,_,_⟩ := project o b r
  refine ⟨theorem2 v run,?_⟩
  intro a ha p hp
  apply depth_bound v run (a:=a) _ hp
  simp only [List.mem_append,← perm.mem_iff] at ha ⊢
  simpa using ha
end Cycle.Plan
