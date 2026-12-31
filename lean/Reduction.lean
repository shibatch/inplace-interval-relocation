import Edges
namespace Cycle
structure Piece where
  s : Int
  d : Int
  es : ES
def Piece.ok (a : Piece) := a.es ≠ [] ∧ Walk a.s a.es a.d
def join (a b : Piece) : Piece := ⟨a.s,b.d,a.es++b.es⟩
def initial (es : ES) := es.map (fun e => Piece.mk e.src e.dst [e])
def starts (as : List Piece) := as.map Piece.s
def stops (as : List Piece) := as.map Piece.d
def paths (as : List Piece) := (as.map Piece.es).flatten
def insides (as : List Piece) := (as.map (fun a => (srcs a.es).tail)).flatten

-- Unit semantics, with reordering of the representation only. The erased
-- point is the common endpoint. A whole interval eliminates such points
-- in succession. Only a closed path may leave the active set.
inductive Reduce (input : ES) : List Piece → List Call → Prop where
  | start : Reduce input (initial input) []
  | reorder {a b cs} : Reduce input a cs → a.Perm b → Reduce input b cs
  | contract {a b rest cs} : Reduce input (a::b::rest) cs → a.d = b.s →
      Reduce input (join a b :: rest) cs
  | emit {a rest cs} (c : Call) : Reduce input (a::rest) cs → a.s = a.d →
      c.es = a.es → Reduce input rest (c::cs)

structure Invariant (input : ES) (as : List Piece) (cs : List Call) : Prop where
  active : ∀ a ∈ as, a.ok
  cycles : ∀ c ∈ cs, closed c.es
  balance : (starts as).Perm (stops as)
  partition : (paths as ++ cover cs).Perm input

variable {input : ES} {as : List Piece} {cs : List Call}
theorem basic (h : Reduce input as cs) (p : (srcs input).Perm (dsts input)) :
    Invariant input as cs := by
  induction h with
  | start =>
    constructor
    · intro a ha
      obtain ⟨e,_,rfl⟩ := List.mem_map.mp ha
      simp [Piece.ok, Walk]
    · simp
    · simpa [starts,stops,initial,Function.comp_def,srcs,dsts] using p
    · have z (es : ES) : paths (initial es) = es := by
        induction es with
        | nil => rfl
        | cons e es ih => change e :: paths (initial es) = _; rw [ih]
      simp [z,cover]
  | reorder _ eq ih =>
    exact ⟨fun a ha => ih.active a (eq.mem_iff.mpr ha), ih.cycles,
      (eq.map Piece.s).symm.trans (ih.balance.trans (eq.map Piece.d)),
      ((eq.map Piece.es).flatten.symm.append_right _).trans ih.partition⟩
  | @contract a b rest cs _ mid ih =>
    have ha := ih.active a (by simp)
    have hb := ih.active b (by simp)
    constructor
    · intro x hx
      rcases List.mem_cons.mp hx with rfl|hr
      · exact ⟨by simp [join, ha.1], walk_append.mpr ⟨a.d,ha.2,mid.symm ▸ hb.2⟩⟩
      · exact ih.active x (by simp [hr])
    · exact ih.cycles
    · have e : (a.s::b.s::starts rest).Perm (a.d::b.d::stops rest) := ih.balance
      rw [mid] at e
      exact ((List.Perm.swap _ _ _).trans e).cons_inv
    · simpa [paths,join,List.append_assoc] using ih.partition
  | @emit a rest cs c _ loop eq ih =>
    constructor
    · exact fun x hx => ih.active x (by simp [hx])
    · intro x hx
      rcases List.mem_cons.mp hx with rfl|hr
      · have w := (ih.active a (by simp)).2
        rw [← loop] at w
        exact ⟨a.s, eq.symm ▸ w⟩
      · exact ih.cycles x hr
    · have e : (a.s::starts rest).Perm (a.d::stops rest) := ih.balance
      rw [loop] at e
      exact e.cons_inv
    · have z : ((paths rest ++ a.es) ++ cover cs).Perm
          ((a.es ++ paths rest) ++ cover cs) :=
        List.perm_append_comm.append_right _
      rw [List.append_assoc] at z
      have q : (a.es ++ paths rest ++ cover cs).Perm input := ih.partition
      change (paths rest ++ (c.es ++ cover cs)).Perm input
      rw [eq]
      exact z.trans q

theorem source_partition (ok : ∀ a ∈ as, a.ok) :
    (srcs (paths as)).Perm (starts as ++ insides as) := by
  induction as with
  | nil => exact .refl _
  | cons a as ih =>
    obtain ⟨ne,w⟩ := ok a (by simp)
    have s : srcs a.es = a.s :: (srcs a.es).tail := by
      cases h : a.es with
      | nil => contradiction
      | cons e es =>
        rw [h] at w
        simp [srcs,show a.s = e.src from w.1]
    specialize ih (fun x hx => ok x (by simp [hx]))
    change (srcs (a.es ++ paths as)).Perm
      (a.s :: (starts as ++ ((srcs a.es).tail ++ insides as)))
    have f : srcs (a.es ++ paths as) = srcs a.es ++ srcs (paths as) :=
      List.map_append
    rw [f]
    conv => lhs; rw [s]
    have sw : (((srcs a.es).tail ++ starts as) ++ insides as).Perm
        ((starts as ++ (srcs a.es).tail) ++ insides as) :=
      List.perm_append_comm.append_right _
    rw [List.append_assoc,List.append_assoc] at sw
    exact ((ih.append_left _).trans sw).cons _

-- With one outgoing edge per input vertex, listing starts, all interiors,
-- then the vertices of closed cycles lists every vertex exactly once.
theorem lemma1 (h : Reduce input as cs) (p : (srcs input).Perm (dsts input))
    (nd : (srcs input).Nodup) :
    Invariant input as cs ∧
    (starts as ++ insides as ++ srcs (cover cs)).Perm (srcs input) ∧
    (starts as ++ insides as ++ srcs (cover cs)).Nodup := by
  have i := basic h p
  have s := (source_partition i.active).symm.append_right (srcs (cover cs))
  have q : (srcs (paths as) ++ srcs (cover cs)).Perm (srcs input) := by
    simpa [srcs] using i.partition.map Edge.src
  exact ⟨i,s.trans q,(s.trans q).nodup_iff.mpr nd⟩

theorem finished (h : Reduce input [] cs) (p : (srcs input).Perm (dsts input)) :
    (∀ c ∈ cs, closed c.es) ∧ (cover cs).Perm input := by
  have i := basic h p
  exact ⟨i.cycles, i.partition⟩

end Cycle
#print axioms Cycle.lemma1
