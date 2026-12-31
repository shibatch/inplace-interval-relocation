import Full

namespace Cycle.Plan.Stop
abbrev Rows := RowList × RowList
structure State where
  rows : Rows
  groups : RowList
  phases : Nat
  removed : Nat
  records : Nat

def Reach (input : RowList) (u : State) :=
  Schedule input u.rows u.groups u.phases u.removed u.records
def Done (u : State) := u.rows = ([],[])
def cost (u : State) := u.phases + u.removed
def mass (u : State) := span u.rows.1

-- Expose exactly one transition of Schedule, without embedding a
-- termination hypothesis or requiring that a continuation exists.
inductive Step : State → State → Prop where
  | strict {s w a l t x y z i d P} :
    a.w < w.w →
    transport ((a::l)++t) (editAll s w (span (a::l)) 0 (a::l) ++ t) x y →
    Step ⟨orient s (w::x) ((a::l) ++ w::t),z,i,d,P⟩
      ⟨orient s ({w with w := left w.w (a::l)}::y)
        (splice w (a::l) (editAll s w (span (a::l)) 0 (a::l)) t),
        z,i+1,d,P + fresh w.w (span (a::l)) 0 (a::l)⟩
  | tie {a b x y u v z i d P} : a.w = b.w →
    Step ⟨(a::(x++b::y),b::(u++a::v)),z,i,d,P⟩
         ⟨(x++merge b a::y,u++merge b a::v),z,i,d+1,P+1⟩
  | emit {a x y z i d P} :
    Step ⟨(a::x,a::y),z,i,d,P⟩ ⟨(x,y),a::z,i,d+1,P+1⟩

variable {u v : State} {input : RowList} {L : Nat}

theorem preserve (r : Reach input u) (e : Step u v) : Reach input v := by
  cases e with
  | strict h t => exact Schedule.strict r h t
  | tie h => exact Schedule.tie r h
  | emit => exact Schedule.emit r

theorem count (e : Step u v) : cost v = cost u + 1 := by
  cases e <;> simp only [cost] <;> omega

-- Lift a permutation through the projection. This also works with
-- duplicate labels: the companion of each occurrence moves with it.
theorem liftPairs {xs ys : RowList} (p : xs.Perm ys) (l : List (Label × Label))
    (eq : l.map Prod.fst = xs) :
    ∃ t : List (Label × Label), t.Perm l ∧ t.map Prod.fst = ys := by
  induction p generalizing l with
  | nil => exact ⟨l,.refl _,eq⟩
  | cons a h ih =>
    cases l with
    | nil => contradiction
    | cons b l =>
      obtain ⟨e,f⟩ := List.cons.inj eq
      obtain ⟨t,k,j⟩ := ih l f
      exact ⟨b::t,k.cons _,by simp only [List.map_cons,e,j]⟩
  | swap a b rest =>
    cases l with
    | nil => contradiction
    | cons c t =>
      cases t with
      | nil => simp at eq
      | cons d t =>
        simp only [List.map_cons,List.cons.injEq] at eq
        exact ⟨d::c::t,List.Perm.swap _ _ _,by simp [eq.1,eq.2.1,eq.2.2]⟩
  | trans _ _ ih jh =>
    obtain ⟨m,k,j⟩ := ih l eq
    obtain ⟨n,g,f⟩ := jh m j
    exact ⟨n,g.trans k,f⟩

theorem canTransport {old new x : RowList} (p : old.Perm x)
    (n : old.length = new.length) : ∃ y, transport old new x y := by
  have e : (old.zip new).map Prod.fst = old := by
    clear p
    induction old generalizing new with
    | nil => simp
    | cons a l ih =>
      cases new with
      | nil => simp at n
      | cons b t => simp at n; simp [ih n]
  obtain ⟨t,h,j⟩ := liftPairs p _ e
  exact ⟨_,t,h,j,rfl⟩

theorem edits_len (s w B u xs) : (editAll s w B u xs).length = xs.length := by
  induction xs generalizing u <;> simp_all [editAll]

theorem strictReady (s : Bool) {w a : Label} {x y : RowList}
    (p : (w::x).Perm (a::y)) (h : a.w < w.w) (z i d P) :
    ∃ v, Step ⟨orient s (w::x) (a::y),z,i,d,P⟩ v := by
  have ne : w ≠ a := by intro e; subst w; omega
  have mem := (p.mem_iff.mp (List.mem_cons_self ..))
  obtain ⟨l,t,rfl⟩ := List.append_of_mem ((List.mem_cons.mp mem).resolve_left ne)
  have perm : ((a::l) ++ t).Perm x := (List.perm_middle.symm.trans p.symm).cons_inv
  obtain ⟨y,tr⟩ := canTransport (new:=editAll s w (span (a::l)) 0 (a::l) ++ t)
    perm (by simp only [List.length_append,edits_len])
  exact ⟨_,Step.strict (l:=l) (t:=t) h tr⟩

theorem progress (p : u.rows.1.Perm u.rows.2) (live : ¬ Done u) : ∃ v, Step u v := by
  obtain ⟨⟨x,y⟩,z,i,d,P⟩ := u
  change x.Perm y at p
  have n := p.length_eq
  cases x with
  | nil =>
    cases y with
    | nil => exact False.elim (live rfl)
    | cons => simp at n
  | cons a x =>
    cases y with
    | nil => simp at n
    | cons b y =>
      by_cases h : a = b
      · subst b; exact ⟨_,.emit⟩
      by_cases ha : b.w < a.w
      · exact strictReady true p ha z i d P
      by_cases hb : a.w < b.w
      · exact strictReady false p.symm hb z i d P
      have m := List.mem_cons.mp (p.mem_iff.mp (List.mem_cons_self ..))
      have j := List.mem_cons.mp (p.symm.mem_iff.mp (List.mem_cons_self ..))
      obtain ⟨l,t,rfl⟩ := List.append_of_mem (m.resolve_left h)
      obtain ⟨f,g,rfl⟩ := List.append_of_mem (j.resolve_left (Ne.symm h))
      exact ⟨_,Step.tie (x:=f) (y:=g) (u:=l) (v:=t) (by omega)⟩

theorem done_stops (e : Step u v) : ¬ Done u := by
  cases e with
  | @strict s => cases s <;> simp [Done,orient]
  | _ => simp [Done]

theorem terminal_iff (o : ok L input) (b : bounded 1 input) (r : Reach input u) :
    (¬ ∃ v, Step u v) ↔ Done u := by
  constructor
  · intro f
    exact Classical.byContradiction fun h => f (progress (project o b r).1 h)
  · rintro h ⟨_,e⟩
    exact done_stops e h

theorem span_join (x y) : span (x ++ y) = span x + span y := by
  induction x <;> simp_all [span,Nat.add_assoc]

theorem span_eq {x y} (p : List.Perm x y) : span x = span y := by
  induction p with
  | nil => rfl
  | cons a _ ih => simp [span,ih]
  | swap => simp [span,Nat.add_left_comm]
  | trans _ _ h j => exact h.trans j

theorem span_edit (s w B u xs) : span (editAll s w B u xs) = span xs := by
  induction xs generalizing u <;> simp_all [editAll,span,edit_width]

theorem strict_span {w a : Label} {l t x y : RowList} {s : Bool}
    (lt : a.w < w.w)
    (tr : transport ((a::l)++t) (editAll s w (span (a::l)) 0 (a::l) ++ t) x y)
    (pos : 0 < a.w) :
    span ({w with w := left w.w (a::l)}::y) < span (w::x) := by
  obtain ⟨p,q⟩ := views tr (by simp only [List.length_append,edits_len])
  have loss := (first_loss w.w a l lt).2
  rw [span,span,span_eq p,span_eq q,span_join,span_join,span_edit]
  dsimp only
  omega

theorem decrease (o : ok L input) (b : bounded 1 input) (r : Reach input u)
    (e : Step u v) : mass v < mass u := by
  have before := project o b r
  have after := project o b (preserve r e)
  cases e with
  | @strict s w a l t x y z i d P lt tr =>
    obtain ⟨p,_,run,_,_⟩ := (turn s).mp before
    have pos := ((safe o b (run.perm p)).sizes a (by simp)).1
    have h := strict_span lt tr pos
    have k := span_eq ((turn s).mp after).1
    have j := span_eq p
    cases s
    · dsimp only at k j
      change span (splice _ _ _ _) < span ((a::l)++w::t)
      rw [← k,← j]; exact h
    · exact h
  | @tie a c x y u v z i d P eq =>
    obtain ⟨_,_,run,_,_⟩ := before
    have pos := ((safe o b run).sizes a (by simp)).1
    simp only [mass,span_join,span,merge]
    omega
  | @emit a x y z i d P =>
    obtain ⟨_,_,run,_,_⟩ := before
    have pos := ((safe o b run).sizes a (by simp)).1
    simp only [mass,span]
    omega

-- Every choice is covered, and a nonterminal branch must have a child.
-- The index bounds the number of remaining transitions on every branch.
inductive Finishes : Nat → State → Prop where
  | stop {k u} : Done u → Finishes k u
  | more {k u} : (∃ v, Step u v) → (∀ v, Step u v → Finishes k v) → Finishes (k+1) u

theorem all_finish (o : ok L input) (b : bounded 1 input) (r : Reach input u)
    (k : Nat) (lim : mass u ≤ k) : Finishes k u := by
  induction k generalizing u with
  | zero =>
    apply Finishes.stop
    apply (terminal_iff o b r).mp
    rintro ⟨v,e⟩
    have := decrease o b r e
    omega
  | succ k ih =>
    by_cases h : Done u
    · exact .stop h
    refine .more (progress (project o b r).1 h) ?_
    intro v e
    have := decrease o b r e
    exact ih (preserve r e) (by omega)

theorem no_infinite {k : Nat} (h : Finishes k u) :
    ¬ ∃ path : Nat → State, path 0 = u ∧ ∀ n, Step (path n) (path (n+1)) := by
  induction h with
  | stop d =>
    rintro ⟨f,e,h⟩
    exact done_stops (h 0) (e.symm ▸ d)
  | more _ _ ih =>
    rintro ⟨f,e,h⟩
    have first := h 0
    rw [e] at first
    exact ih _ first ⟨fun n => f (n+1),rfl,fun n => h (n+1)⟩

inductive Chain : State → State → Nat → Prop where
  | refl {u} : Chain u u 0
  | next {u v w n} : Step u v → Chain v w n → Chain u w (n+1)

theorem extend {k} (h : Finishes k u) : ∃ v n, Chain u v n ∧ Done v ∧ n ≤ k := by
  induction h with
  | stop d => exact ⟨_,0,.refl,d,Nat.zero_le _⟩
  | more op _ ih =>
    obtain ⟨v,e⟩ := op
    obtain ⟨w,n,c,d,l⟩ := ih _ e
    exact ⟨w,n+1,.next e c,d,by omega⟩

theorem prefix_facts {n} (o : ok L input) (b : bounded 1 input)
    (r : Reach input u) (c : Chain u v n) :
    Reach input v ∧ cost v = cost u + n ∧ mass v + n ≤ mass u := by
  induction c with
  | refl => exact ⟨r,rfl,by simp⟩
  | next e _ ih =>
    obtain ⟨a,j,m⟩ := ih (preserve r e)
    have := count e
    have := decrease o b r e
    exact ⟨a,by omega,by omega⟩

def start (ms : Input) : State :=
  ⟨(initialRow true (normalize ms),initialRow false (normalize ms)),[],
    0,0,(initLabels (normalize ms)).length⟩

theorem starting (ms) : Reach (initLabels (normalize ms)) (start ms) :=
  sorted_start _

def limit (R L : Nat) := 20*R*bits L + 5*R
variable {ms : Input}

theorem cost_bound (valid : validWidths L (normalize ms))
    (r : Reach (initLabels (normalize ms)) u) : cost u ≤ limit ms.length L := by
  obtain ⟨o,b,_⟩ := completion valid
  obtain ⟨_,_,a,_,_⟩ := project o b r
  obtain ⟨p,d,_⟩ := phase_totals valid a
  exact Nat.add_le_add p d

theorem bounded_finish (valid : validWidths L (normalize ms))
    (r : Reach (initLabels (normalize ms)) u) (k : Nat)
    (budget : limit ms.length L ≤ cost u + k) : Finishes k u := by
  obtain ⟨o,b,_⟩ := completion valid
  induction k generalizing u with
  | zero =>
    apply Finishes.stop
    apply (terminal_iff o b r).mp
    rintro ⟨v,e⟩
    have := cost_bound valid (preserve r e)
    have := count e
    omega
  | succ k ih =>
    by_cases h : Done u
    · exact .stop h
    refine .more (progress (project o b r).1 h) ?_
    intro v e
    have := count e
    exact ih (preserve r e) (by omega)

-- Conversely every Schedule derivation decomposes into our Steps.
theorem decompose {rows z i d P} (r : Schedule input rows z i d P) :
    ∃ x y : RowList, x.Perm input ∧ y.Perm input ∧
      Chain ⟨(x,y),[],0,0,input.length⟩ ⟨rows,z,i,d,P⟩ (i+d) := by
  have snoc {s t w n} (c : Chain s t n) (e : Step t w) : Chain s w (n+1) := by
    induction c with
    | refl => exact .next e .refl
    | next h _ ih => exact .next h (ih e)
  induction r with
  | start p q => exact ⟨_,_,p,q,.refl⟩
  | @strict s w a l t x y z i d P _ h tr ih =>
    obtain ⟨f,g,m,n,c⟩ := ih
    rw [show i+1+d = i+d+1 by omega]
    exact ⟨f,g,m,n,snoc c (.strict (l:=l) (t:=t) h tr)⟩
  | @tie a b x y u v z i d P _ h ih =>
    obtain ⟨f,g,m,n,c⟩ := ih
    rw [← Nat.add_assoc]
    exact ⟨f,g,m,n,snoc c (.tie (x:=x) (y:=y) (u:=u) (v:=v) h)⟩
  | emit _ ih =>
    obtain ⟨f,g,m,n,c⟩ := ih
    rw [← Nat.add_assoc]
    exact ⟨f,g,m,n,snoc c .emit⟩

def maxWidth : Input → Nat
  | [] => 0
  | a::xs => max a.w (maxWidth xs)

def Positive (xs : Input) := ∀ a ∈ xs, 0 < a.w

theorem normalized_valid (pos : Positive ms) :
    validWidths (maxWidth (normalize ms)) (normalize ms) := by
  have fusePos (xs) (h : Positive xs) : Positive (fuse xs) := by
    induction xs with
    | nil => simp [fuse,Positive]
    | cons a l ih =>
      simp only [Positive,List.forall_mem_cons] at h
      specialize ih h.2
      rw [fuse]
      cases e : fuse l with
      | nil => simp [Positive,h.1]
      | cons b t =>
        rw [e] at ih
        simp only [Positive,List.forall_mem_cons] at ih
        change Positive (if a.s+a.w=b.s ∧ a.d+a.w=b.d then {a with w:=a.w+b.w}::t else a::b::t)
        split
        · simp only [Positive,List.forall_mem_cons]; exact ⟨Nat.add_pos_left h.1 _,ih.2⟩
        · simp only [Positive,List.forall_mem_cons]; exact ⟨h.1,ih⟩
  have mx (xs : Input) : ∀ a ∈ xs, a.w ≤ maxWidth xs := by
    induction xs with
    | nil => simp
    | cons a l ih =>
      simp only [List.forall_mem_cons,maxWidth]
      exact ⟨Nat.le_max_left _ _,fun b h => Nat.le_trans (ih b h) (Nat.le_max_right _ _)⟩
  have norm : Positive (normalize ms) := by
    apply fusePos
    intro a ha
    unfold normOrder at ha
    exact pos a (List.mem_filter.mp ((List.mergeSort_perm _ _).mem_iff.mp ha)).1
  exact fun a ha => ⟨norm a ha,mx _ a ha⟩

def budget (ms : Input) :=
  min (mass (start ms)) (limit ms.length (maxWidth (normalize ms)))

theorem termination (pos : Positive ms) : Finishes (budget ms) (start ms) := by
  have valid := normalized_valid pos
  obtain ⟨o,b,_⟩ := completion valid
  unfold budget
  by_cases h : mass (start ms) ≤ limit ms.length (maxWidth (normalize ms))
  · rw [Nat.min_eq_left h]
    exact all_finish o b (starting ms) _ (Nat.le_refl _)
  · rw [Nat.min_eq_right (by omega)]
    exact bounded_finish valid (starting ms) _ (Nat.le_add_left _ _)

theorem any_prefix (pos : Positive ms) {n} (c : Chain (start ms) u n) :
    n ≤ budget ms ∧ ((¬ ∃ v, Step u v) ↔ Done u) ∧
    Finishes (budget ms - n) u ∧
    ¬ ∃ f : Nat → State, f 0 = u ∧ ∀ j, Step (f j) (f (j+1)) := by
  have valid := normalized_valid pos
  obtain ⟨o,b,_⟩ := completion valid
  obtain ⟨r,e,h⟩ := prefix_facts o b (starting ms) c
  have a := cost_bound valid r
  have z : cost (start ms) = 0 := rfl
  have f : Finishes (budget ms - n) u := by
    unfold budget
    by_cases j : mass (start ms) ≤ limit ms.length (maxWidth (normalize ms))
    · rw [Nat.min_eq_left j]
      exact all_finish o b r _ (by omega)
    · rw [Nat.min_eq_right (by omega)]
      exact bounded_finish valid r _ (by omega)
  exact ⟨by unfold budget; omega,terminal_iff o b r,f,no_infinite f⟩

theorem completed_plan (pos : Positive ms) :
    ∃ z i d P, Chain (start ms) ⟨([],[]),z,i,d,P⟩ (i+d) ∧
      Schedule (initLabels (normalize ms)) ([],[]) z i d P ∧
      i+d ≤ budget ms ∧ P ≤ 410*ms.length*ms.length*bits (maxWidth (normalize ms)) := by
  obtain ⟨⟨rows,z,i,d,P⟩,n,c,done,le⟩ := extend (termination pos)
  change rows = ([],[]) at done
  subst rows
  have valid := normalized_valid pos
  obtain ⟨o,b,_⟩ := completion valid
  obtain ⟨r,e,_⟩ := prefix_facts o b (starting ms) c
  change i+d = 0+n at e
  rw [Nat.zero_add] at e
  subst n
  exact ⟨z,i,d,P,c,r,le,(theorem2_rows valid r).1⟩
end Cycle.Plan.Stop
