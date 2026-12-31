import Std

/-! Review 37, Lemma 3. Cost semantics for a completed Cycle plan.
    All arithmetic in the cost model is word arithmetic (§5). -/
namespace Cycle

-- A row of the append-only table. A repeat stores k = count - 1.
inductive Row where
  | leaf (real : Bool) (s d : Int)
  | cat (a b : Nat)
  | rep (a k : Nat) (o t : Int)
abbrev Graph := Nat → Row

-- Proof-level view of a table reference, preserving shared subexpressions
-- by index in the graph. This tree need never be allocated by the executor.
inductive Path where
  | leaf (real : Bool) (s d : Int)
  | cat (a b : Path)
  | rep (a : Path) (k : Nat) (o t : Int)

inductive At (g : Graph) : Nat → Path → Prop where
  | leaf {i r s d} : g i = .leaf r s d → At g i (.leaf r s d)
  | cat {i j l a b} : g i = .cat j l → j < i → l < i →
      At g j a → At g l b → At g i (.cat a b)
  | rep {i j a k o t} : g i = .rep j k o t → j < i →
      At g j a → At g i (.rep a k o t)

def edges : Path → Nat
  | .leaf .. => 1
  | .cat a b => edges a + edges b
  | .rep a k _ _ => (k+1) * edges a

def real : Path → Nat
  | .leaf r _ _ => if r then 1 else 0
  | .cat a b => real a + real b
  | .rep a k _ _ => (k+1) * real a

def nodes : Path → Nat
  | .leaf .. => 1
  | .cat a b => 1 + nodes a + nodes b
  | .rep a k _ _ => 1 + (k+1) * nodes a

def ht : Path → Nat
  | .leaf .. => 1
  | .cat a b => 1 + max (ht a) (ht b)
  | .rep a _ _ _ => 1 + ht a

-- Cost-relevant projection of §§4.4-4.5. Both orders, including k = 0.
inductive Root : Path → Prop where
  | leaf {r s d} : Root (.leaf r s d)
  | merge {a b} : Root a → Root b → Root (.cat a b)
  | src {a b k o t} : Root a → Root b → Root (.cat a (.rep b k o t))
  | dst {a b k o t} : Root a → Root b → Root (.cat (.rep b k o t) a)

theorem root_bound {p} (hp : Root p) : nodes p + 2 ≤ 3 * edges p := by
  induction hp with
  | leaf => simp [nodes, edges]
  | merge _ _ ia ib => simp only [nodes, edges]; omega
  | @src a b k o t _ _ ia ib | @dst a b k o t _ _ ia ib =>
    have h := Nat.mul_le_mul_left (k+1) ib
    rw [Nat.mul_add, Nat.mul_left_comm (k+1) 3] at h
    simp only [nodes, edges]
    omega

structure Band (g : Graph) where
  id : Nat
  p : Path
  width : Nat
  positive : 0 < width
  ref : At g id p

variable {g : Graph}
abbrev Bands (g : Graph) := List (Band g)
def mass (f : Path → Nat) (xs : Bands g) :=
  (xs.map (fun x => x.width * f x.p)).sum

theorem mass_cons (f : Path → Nat) (x : Band g) (xs : Bands g) :
    mass f (x::xs) = x.width * f x.p + mass f xs := by simp [mass]

def Good (xs : Bands g) := ∀ x ∈ xs, Root x.p

-- q complete passes can be accounted for one loser at a time.
-- The remaining width before loser j is W0 - q*u_(j-1), whereas
-- offsets are always measured from the original W0.
def joined (source : Bool) (a b : Path) (k : Nat) (o t : Int) : Path :=
  if source then .cat a (.rep b k o t) else .cat (.rep b k o t) a

def phasePath (source : Bool) (loser winner : Path) (k W u B : Nat) :=
  if source then joined true loser winner k ((W:Int)-u) (-(B:Int))
  else joined false loser winner k ((W:Int)-u-k*(B:Int)) (B:Int)

def elementary (source : Bool) (a b : Path) (w d : Nat) :=
  joined source a b 0 ((w:Int)-d) 0

-- Width and output path constraints of one local update. Offsets, strides
-- and which labels are selected do not affect the counting invariant.
inductive Update (a b : Band g) : Bands g → Prop where
  | merge (c : Band g) : a.width = b.width → c.width = a.width →
      c.p = .cat a.p b.p → Update a b [c]
  | strict (c w : Band g) (src : Bool) (k : Nat) (o t : Int) :
      c.width = a.width → b.width = w.width + (k+1)*a.width →
      w.p = b.p → c.p = joined src a.p b.p k o t → Update a b [c,w]

theorem elementary_update (a b c w : Band g) (src : Bool)
    (h : c.width = a.width) (j : b.width = w.width + a.width)
    (l : w.p = b.p) (e : c.p = elementary src a.p b.p b.width a.width) :
    Update a b [c,w] :=
  .strict c w src 0 ((b.width:Int)-a.width) 0 h (by simpa using j) l e

theorem phase_update (a b c w : Band g) (src : Bool) (k W u B : Nat)
    (h : c.width = a.width) (j : b.width = w.width + (k+1)*a.width)
    (l : w.p = b.p) (e : c.p = phasePath src a.p b.p k W u B) :
    Update a b [c,w] := by
  cases src
  · exact .strict c w false k ((W:Int)-u-k*(B:Int)) B h j l e
  · exact .strict c w true k ((W:Int)-u) (-(B:Int)) h j l e

def Additive (f : Path → Nat) :=
  (∀ a b, f (.cat a b) = f a + f b) ∧
  (∀ a k o t, f (.rep a k o t) = (k+1)*f a)

theorem preserve {a b : Band g} {ys} (u : Update a b ys)
    {f} (hf : Additive f) : mass f ys = a.width*f a.p + b.width*f b.p := by
  cases u with
  | merge c h j e => simp [mass, e, hf.1, j, h, Nat.mul_add]
  | strict c w s k o t h j l e =>
    cases s <;> simp [mass, e, joined, hf.1, hf.2, l, h, j, Nat.mul_add,
      Nat.add_mul, Nat.mul_assoc, Nat.mul_left_comm, Nat.mul_comm,
      Nat.add_assoc, Nat.add_comm, Nat.add_left_comm]

theorem roots {a b : Band g} {ys} (u : Update a b ys)
    (ha : Root a.p) (hb : Root b.p) : Good ys := by
  cases u with
  | merge c h j e => simp [Good, e, Root.merge ha hb]
  | strict c w s k o t h j l e =>
    cases s <;> simp [Good, e, l, joined, hb, Root.src ha hb, Root.dst ha hb]

-- A derivation in a fixed final arena. Reordering forgets the two row
-- orders; emitting freezes a band without modifying it.
inductive History (g : Graph) (V : Nat) : Bands g → Bands g → Prop where
  | start (xs : Bands g) (holes : Nat) :
      (∀ x ∈ xs, ∃ r s d, x.p = .leaf r s d) →
      mass real xs = V → mass edges xs = V + holes → holes ≤ V →
      History g V xs []
  | reorder {xs ys zs} : History g V xs zs → xs.Perm ys → History g V ys zs
  | update {a b xs ys zs} : History g V (a::b::xs) zs → Update a b ys →
      History g V (ys ++ xs) zs
  | emit {a xs zs} : History g V (a::xs) zs → History g V xs (a::zs)

variable {V : Nat} {xs zs : Bands g}
theorem mass_perm {as bs : Bands g} (f) (p : as.Perm bs) : mass f as = mass f bs := by
  induction p with
  | nil => rfl
  | cons _ _ ih => simp only [mass_cons, ih]
  | swap => simp only [mass_cons]; omega
  | trans _ _ i j => exact i.trans j

theorem volume (h : History g V xs zs) {f} (hf : Additive f)
    (Q : Nat → Prop)
    (init : ∀ ys : Bands g, ∀ holes : Nat, mass real ys = V →
      mass edges ys = V + holes → holes ≤ V → Q (mass f ys)) :
    Q (mass f xs + mass f zs) := by
  induction h with
  | start ys n _ r e l => simpa [mass] using init ys n r e l
  | reorder _ p ih =>
    rw [← mass_perm f p]; exact ih
  | update _ u ih =>
    have app (as bs : Bands g) : mass f (as ++ bs) = mass f as + mass f bs := by
      induction as with
      | nil => simp [mass]
      | cons _ _ i => simp only [List.cons_append, mass_cons, i, Nat.add_assoc]
    rw [app, preserve u hf]
    simp only [mass_cons, Nat.add_assoc] at ih ⊢
    exact ih
  | emit _ ih =>
    simp only [mass_cons, Nat.add_assoc, Nat.add_left_comm, Nat.add_comm] at *
    exact ih

theorem generated (h : History g V xs zs) : Good xs ∧ Good zs := by
  induction h with
  | start ys n leaves _ _ _ =>
    refine ⟨?_, by simp [Good]⟩
    intro a ha
    obtain ⟨r,s,d,e⟩ := leaves a ha
    rw [e]; exact .leaf
  | reorder _ p ih => exact ⟨fun x hx => ih.1 x (p.mem_iff.mpr hx), ih.2⟩
  | update _ u ih =>
    simp only [Good, List.forall_mem_cons, List.forall_mem_append] at *
    exact ⟨⟨roots u ih.1.1 ih.1.2.1, ih.1.2.2⟩, ih.2⟩
  | emit _ ih =>
    simp only [Good, List.forall_mem_cons] at *
    exact ⟨ih.1.2, ih.1.1, ih.2⟩

def lanes (ys : Bands g) := (ys.map Band.width).sum
theorem forest (h : Good xs) :
    mass nodes xs + 2 * lanes xs ≤ 3 * mass edges xs := by
  induction xs with
  | nil => simp [mass, lanes]
  | cons a as ih =>
    simp only [Good, List.forall_mem_cons] at h
    have t := Nat.mul_le_mul_left a.width (root_bound h.1)
    rw [Nat.mul_add, Nat.mul_left_comm a.width 3, Nat.mul_comm a.width 2] at t
    specialize ih h.2
    simp only [mass_cons, lanes, List.map_cons, List.sum_cons] at *
    omega

theorem completed (h : History g V [] zs) :
    mass real zs = V ∧ mass edges zs ≤ 2*V ∧ mass nodes zs + 2*lanes zs ≤ 6*V := by
  have r := volume h (f:=real) ⟨fun _ _ => rfl, fun _ _ _ _ => rfl⟩
    (fun n => n = V) (fun _ _ e _ _ => e)
  have e := volume h (f:=edges) ⟨fun _ _ => rfl, fun _ _ _ _ => rfl⟩
    (fun n => n ≤ 2*V) (by intros; omega)
  have z (f) : mass f ([] : Bands g) = 0 := rfl
  simp only [z, Nat.zero_add] at r e
  have := forest (generated h).2
  omega

-- Reverse block semantics (§4.7). loop n o t b calls b n times with
-- base o+j*t. An empty range is represented by skip.
inductive Code where
  | skip
  | move (s d : Int)
  | save (s : Int)
  | restore (d : Int)
  | seq (a b : Code)
  | loop (n : Nat) (o t : Int) (body : Code)
deriving Repr

-- One tick per dispatch. A move additionally charges two address
-- calculations and two memory accesses. Loop ticks include stepping
-- the address/counter. The metric counts abstract RAM operations.
def work : Code → Nat
  | .skip => 1
  | .move .. => 5
  | .save .. | .restore .. => 4
  | .seq a b => 1 + work a + work b
  | .loop n _ _ a => 1 + n*(1 + work a)

-- One fixed-size frame per active call. A loop reuses its own frame.
def peak : Code → Nat
  | .seq a b => 1 + max (peak a) (peak b)
  | .loop _ _ _ a => 1 + peak a
  | _ => 1

def writes : Code → Nat
  | .move .. | .restore .. => 1
  | .seq a b => writes a + writes b
  | .loop n _ _ a => n * writes a
  | _ => 0

theorem paid (b : Code) : writes b ≤ work b := by
  induction b with
  | seq _ _ ia ib => simp only [writes, work]; omega
  | loop n _ _ a ia =>
    have := Nat.mul_le_mul_left n (show writes a ≤ 1 + work a by omega)
    simp only [writes, work]; omega
  | _ => simp [writes, work]

def full : Path → Code
  | .leaf r s d => if r then .move s d else .skip
  | .cat a b => .seq (full b) (full a)
  | .rep a k o t => .loop (k+1) (o+k*t) (-t) (full a)

theorem full_cost (p) : work (full p) + 1 ≤ 6*nodes p ∧
    peak (full p) ≤ ht p ∧ writes (full p) = real p := by
  induction p with
  | leaf r s d => cases r <;> simp [full, work, nodes, ht, peak, writes, real]
  | cat a b ia ib =>
    simp only [full, work, nodes, ht, peak, writes, real]
    omega
  | rep a k o t ia =>
    have m := Nat.mul_le_mul_left (k+1) ia.1
    rw [Nat.mul_left_comm (k+1) 6, Nat.add_comm (work _)] at m
    simp only [full, work, nodes, ht, peak, writes, real, ia.2.2, and_true]
    omega

-- Boolean annotation derived once per node during planning.
def purePath : Path → Bool
  | .leaf r _ _ => r
  | .cat a b => purePath a && purePath b
  | .rep a _ _ _ => purePath a

structure Cut where
  pre : Code
  post : Code
  src : Int
  dst : Int
  isReal : Bool

-- Cut at the first virtual edge, or at rank zero when every edge is
-- real. pre and post visit [0,j) and [j+1,m), each in reverse.
def split : Path → Cut
  | .leaf r s d => ⟨.skip, .skip, s, d, r⟩
  | .cat a b =>
    if purePath a && !purePath b then
      let c := split b
      {c with pre := .seq c.pre (full a)}
    else
      let c := split a
      {c with post := .seq (full b) c.post}
  | .rep a k o t =>
    let c := split a
    {c with post := .seq (.loop k (o+k*t) (-t) (full a)) (.loop 1 o 0 c.post)
            pre := .loop 1 o 0 c.pre
            src := c.src + o, dst := c.dst + o}

def cutWork (c : Cut) := work c.pre + work c.post
def cutPeak (c : Cut) := max (peak c.pre) (peak c.post)
def cutWrites (c : Cut) := writes c.pre + writes c.post + (if c.isReal then 1 else 0)

theorem split_cost (p) : cutWork (split p) ≤ 10 * nodes p ∧
    cutPeak (split p) ≤ 2 * ht p := by
  induction p with
  | leaf => simp [split, cutWork, cutPeak, work, peak, nodes, ht]
  | cat a b ia ib =>
    have fa := full_cost a
    have fb := full_cost b
    simp only [cutWork, cutPeak] at ia ib
    simp only [split, nodes, ht]
    split <;> simp only [cutWork, cutPeak, work, peak] <;> omega
  | rep a k o t ia =>
    have fa := full_cost a
    have m := Nat.mul_le_mul_left k fa.1
    rw [Nat.mul_left_comm k 6, Nat.add_comm (work _)] at m
    simp only [cutWork, cutPeak] at ia
    simp only [split, cutWork, cutPeak, work, peak, nodes, ht, Nat.one_mul, Nat.succ_mul, Nat.zero_mul]
    omega

theorem split_exact (p) : (split p).isReal = purePath p ∧
    cutWrites (split p) = real p ∧ (purePath p = true → writes (split p).pre = 0) := by
  induction p with
  | leaf r => cases r <;> simp [split, purePath, cutWrites, writes, real]
  | cat a b ia ib =>
    have fa := (full_cost a).2.2
    have fb := (full_cost b).2.2
    have ea := ia.1
    simp only [cutWrites, ea] at ia
    have eb := ib.1
    simp only [cutWrites, eb] at ib
    cases ha : purePath a <;> cases hb : purePath b <;>
      simp [split, purePath, ha, hb, cutWrites, writes, real, fa, fb, ea, eb] at ia ib ⊢ <;> omega
  | rep a k o t ia =>
    have fa := (full_cost a).2.2
    simp only [cutWrites] at ia
    simp only [split, purePath, cutWrites, writes, real, fa, Nat.one_mul, Nat.succ_mul, Nat.zero_mul]
    clear fa
    refine ⟨ia.1, ?_, by simpa using ia.2.2⟩
    simp only [Nat.zero_add]
    conv => rhs; arg 2; rw [← ia.2.1]
    ac_rfl

def lane (p : Path) : Code :=
  let c := split p
  if c.isReal then .seq (.save c.src) (.seq c.post (.restore c.dst))
  else .seq c.pre c.post

theorem lane_cost (p) :
    work (lane p) ≤ 10 * nodes p + 10 ∧ peak (lane p) ≤ 2*ht p + 2 ∧
    writes (lane p) = real p := by
  obtain ⟨a,b⟩ := split_cost p
  have pos : 0 < ht p := by cases p <;> simp [ht] <;> omega
  obtain ⟨d,e,f⟩ := split_exact p
  simp only [cutWork, cutPeak, cutWrites] at a b e
  cases h : (split p).isReal <;>
    simp [lane, h, work, writes, peak, ← d] at e f ⊢ <;> omega

-- Selection follows one annotated child per level; edits at a cut are
-- compiled before replay. Include this optional descent once per lane.
def seek : Path → Nat
  | .leaf .. => 1
  | .cat a b => 1 + if purePath a && !purePath b then seek b else seek a
  | .rep a _ _ _ => 1 + seek a

theorem seek_bound (p) : seek p ≤ nodes p := by
  induction p with
  | leaf => simp [seek, nodes]
  | cat a b ia ib => simp only [seek, nodes]; split <;> omega
  | rep a k o t ia => simp only [seek, nodes, Nat.succ_mul]; omega

-- Groups are submitted sequentially, not as a deeply nested SEQUENCE.
def group (x : Band g) : Code := .loop x.width 0 1 (lane x.p)
def replay : Bands g → Nat
  | [] => 0
  | x::xs => work (group x) + replay xs
def stores : Bands g → Nat
  | [] => 0
  | x::xs => writes (group x) + stores xs
def frames : Bands g → Nat
  | [] => 0
  | x::xs => max (peak (group x)) (frames xs)
def depth : Bands g → Nat
  | [] => 0
  | x::xs => max (ht x.p) (depth xs)

theorem replay_cost (ys : Bands g) :
    stores ys = mass real ys ∧ stores ys ≤ replay ys ∧
    replay ys + mass seek ys ≤ 11 * mass nodes ys + 12 * lanes ys ∧
    frames ys ≤ 2 * depth ys + 3 := by
  induction ys with
  | nil => simp [stores, replay, mass, lanes, frames]
  | cons x xs ih =>
    obtain ⟨hw,hp,he⟩ := lane_cost x.p
    have pm := paid (group x)
    have w := x.positive
    have hh := seek_bound x.p
    have key := Nat.mul_le_mul_left x.width
      (show (1 + work (lane x.p)) + seek x.p ≤ 11 * nodes x.p + 11 by omega)
    rw [Nat.mul_add, Nat.mul_add x.width (11 * _), Nat.mul_left_comm x.width 11,
      Nat.mul_comm x.width 11] at key
    simp only [frames, depth, stores, replay, group, writes, work, peak, he,
      lanes, List.map_cons, List.sum_cons, mass_cons] at ih pm ⊢
    omega

def execTime (ys : Bands g) := 1 + replay ys

theorem lemma3 (h : History g V [] zs) :
    stores zs = V ∧ V ≤ execTime zs ∧
    execTime zs + mass seek zs ≤ 1 + 66 * V ∧
    frames zs ≤ 2 * depth zs + 3 ∧
    (V = 0 → execTime zs = 1) ∧
    (0 < V → execTime zs ≤ 67 * V) := by
  have a := completed h
  have b := replay_cost zs
  unfold execTime
  omega
end Cycle
#print axioms Cycle.lemma3
