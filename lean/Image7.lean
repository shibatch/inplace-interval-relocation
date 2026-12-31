import Size7
namespace Cycle.Seven
open Six

-- Functional model of a topologically ordered array fill. Indices
-- above the table use a ghost extension for proofs of total functions.
def fill (g : Graph) : Nat → Nat → Info
  | 0 => fun _ => ⟨0,false⟩
  | n+1 =>
    let prev := fill g n
    let a := annotate prev (g n)
    fun j => if j = n then a else prev j

theorem fill_ok (g : Graph) (n : Nat) :
    ∀ {i p}, i < n → At g i p → fill g n i = ⟨edges p,purePath p⟩ := by
  induction n with
  | zero => intros; omega
  | succ n ih =>
    intro i p h a
    rw [fill]
    dsimp only
    split
    · subst i
      cases a with
      | leaf e => rw [e]; rfl
      | cat e x y j k => rw [e,annotate,ih x j,ih y k]; rfl
      | rep e x j => rw [e,annotate,ih x j]; rfl
    · exact ih (by omega) a

def meta (g : Graph) (P i : Nat) := if i < P then fill g P i else info g i
theorem meta_ok (g P) : CorrectInfo g (meta g P) := by
  intro i p a
  unfold meta
  split
  · exact fill_ok g P (by assumption) a
  · exact info_exists g a

structure Image where
  graph : Graph
  P : Nat
  h : Nat
  ds : List (Desc graph)
  valid : fitsTable P h ds

def Image.code (a : Image) := templates a.graph (meta a.graph a.P) a.h a.ds
def Image.fetch (a : Image) (d : Desc a.graph) :=
  make a.graph (meta a.graph a.P) a.h d.band.id d.band.width d.slice

theorem present (a : Image) {d} (i : d ∈ a.ds) : a.fetch d ∈ a.code :=
  List.mem_map_of_mem i

-- This relation binds unit lanes to actual template entries. It imposes
-- no semantic execution or cost premise on the compiled instruction list.
inductive Inst (a : Image) (last : Bool) : Pieces → List Job → Prop where
  | nil : Inst a last [] []
  | cons {p s l} (d : Desc a.graph) (x : Int) :
    d ∈ a.ds → p.ok → p.es = expand d.band.p x →
    Inst a last s l → Inst a last (p::s)
      ((if last then lastAt else firstAt) (a.fetch d) x :: l)

theorem inst_ok {a : Image} {last s l} (h : Inst a last s l) :
    Matches (if last then lastJob a.graph else firstJob a.graph) s l := by
  induction h with
  | nil => exact .nil
  | cons d x i p e _ ih =>
    have t := (make_ok (meta_ok a.graph a.P) d.band.ref (a.valid d i).2
      d.band.width d.slice).1 x _ p e
    cases last
    · exact .cons t.1 ih
    · exact .cons t.2 ih

inductive Issued (a : Image) (K : Nat) : List Call → List Group → Prop where
  | nil : Issued a K [] []
  | word {l z} (d : Desc a.graph) (x : Int) : d ∈ a.ds → Issued a K l z →
    Issued a K (⟨d.band.p,x⟩::l) (.word ⟨d.band.p,x⟩::z)
  | band {cs js l z} : Inst a false (cs.map asPiece) js →
    RealOnly (cover cs) → cs.length ≤ K → Issued a K l z →
    Issued a K (cs++l) (.band js::z)

theorem issued_ok {a K cs gs} (h : Issued a K cs gs) : Groups a.graph K cs gs := by
  induction h with
  | nil => exact .nil
  | word _ _ _ _ ih => exact .word ih
  | band j r k _ ih => exact .band (inst_ok j) r k ih

theorem chunks_ok {a : Image} {ss ls} (h : Matches (Inst a true) ss ls) :
    Matches (Matches (lastJob a.graph)) ss ls := by
  induction h with
  | nil => exact .nil
  | cons j _ ih => exact .cons (inst_ok j) ih

inductive Generated (K : Nat) : ES → Program → List Image → Prop where
  | final {gs S D cs I js} (a : Image) : Trace I S D cs → S.length ≤ K →
    Issued a K cs gs → Inst a false S js →
    Generated K I (.final a.graph gs js) [a]
  | reuse {gs S D cs I ss lists rest imgs} (a : Image) :
    RealOnly I → Trace I S D cs → S.Perm (List.flatten ss) →
    (∀ s ∈ ss, s.length ≤ K) → Issued a K cs gs →
    Matches (Inst a true) ss lists →
    Generated K (residual ss.flatten) rest imgs →
    Generated K I (.reuse a.graph gs lists rest) (a::imgs)

theorem assembled {K I pr imgs} (z : Generated K I pr imgs) : Compiled K I pr := by
  induction z with
  | final _ tr f b j => exact .final tr f (issued_ok b) (inst_ok j)
  | reuse _ l t p f b j _ ih => exact .reuse l t p f (issued_ok b) (chunks_ok j) ih

theorem theorem6 {K I pr imgs} (v : Valid I) (z : Generated K I pr imgs) :
    (∀ m, Relocates I m (execute pr m)) ∧
    (∀ a ∈ imgs, ∀ wave,
      storage a.graph a.P wave a.code ≤ a.P + a.ds.length*(4+24*a.h) + wave ∧
      generation a.graph a.P wave a.code ≤ 3*a.P + a.ds.length*(5+27*a.h) + wave) := by
  exact ⟨fun m => spec (equivalent v (assembled z) m),
    fun a _ w => program_size (meta_ok a.graph a.P) a.valid w⟩
end Cycle.Seven
