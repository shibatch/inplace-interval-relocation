import Private7
namespace Cycle.Seven
-- The same code can serve full-width slices and a short tail. Count all
-- three cut variants even when a descriptor uses only one of them.
structure Template where
  first : Pair
  last : Pair
  cycle : Pair
  rank : Nat
  width : Nat
  slice : Nat

def make (g : Graph) (get : Nat → Info) (h i width slice : Nat) : Template :=
  let r := (get i).count-1
  let c := fun j => (get j).count
  ⟨compile g c h i 0,compile g c h i r,cyclePair g get h i,r,width,slice⟩

def firstAt (u : Template) (x : Int) : Job := ⟨x,u.first,x+u.first.edge.src,0⟩
def lastAt (u : Template) (x : Int) : Job := ⟨x,u.last,x+u.first.edge.src,u.rank⟩

def records (u : Pair) := 1 + size u.pre + size u.post
def footprint (u : Template) := 1 + records u.first + records u.last + records u.cycle
def visits (u : Template) := 1 + u.first.visits + u.last.visits + u.cycle.visits

variable {g : Graph} {get : Nat → Info} {i h : Nat} {p : Path}
theorem make_ok (ok : CorrectInfo g get) (a : At g i p) (d : ht p ≤ h) (w b : Nat) :
    let u := make g get h i w b
    (∀ (x : Int) (s : Piece), s.ok → s.es = expand p x →
      firstJob g s (firstAt u x) ∧ lastJob g s (lastAt u x)) ∧
    unpackCut g u.cycle = split p ∧
    footprint u ≤ 4+24*h ∧ visits u ≤ 1+3*h := by
  let c := fun j => (get j).count
  have ann : Annotated g c := by intro j q e; simp [c,ok e]
  have z := pos_edges p
  have l : (get i).count = edges p := by rw [ok a]
  have f := cut_correct ann a 0 0 z d
  have t := cut_correct ann a 0 ((get i).count-1) (by omega) d
  obtain ⟨cy,cb⟩ := private_ok ok a d
  refine ⟨?_,cy,?_,?_⟩
  · intro x s hs e
    have fst := (cut_correct ann a x 0 z d).1
    have lst := (cut_correct ann a x ((get i).count-1) (by omega) d).1
    rw [← e] at fst lst
    refine ⟨⟨hs,fst⟩,hs,?_,?_,lst⟩
    · obtain ⟨a',b',eq,ne,_,_⟩ := fst
      have z' := List.eq_nil_of_length_eq_zero ne
      subst a'
      have walk := hs.2
      rw [eq] at walk
      exact walk.1.symm
    · change (get i).count-1 = s.es.length-1
      rw [e,path_length,l]
  · simp only [small,footprint,make,records,c] at *
    omega
  · simp only [small,visits,make,c] at *
    omega

structure Desc (g : Graph) where
  band : Band g
  slice : Nat

def templates (g : Graph) (get : Nat → Info) (h : Nat) (ds : List (Desc g)) :=
  ds.map (fun d => make g get h d.band.id d.band.width d.slice)

def fitsTable (P h : Nat) (ds : List (Desc g)) :=
  ∀ d ∈ ds, d.band.id < P ∧ ht d.band.p ≤ h

def table (g : Graph) (P : Nat) := (List.range P).map (lower ∘ g)
theorem table_ok (g P i) (hi : i < P) : (table g P)[i]? = some (lower (g i)) := by
  simp [table,List.getElem?_eq_getElem,hi]

-- One generic instruction and two constant-work passes per path row.
-- One unit for each cut visit or emitted record. Explicit waves are
-- already listed, so each entry adds one unit to both metrics.
def storage (g : Graph) (P wave : Nat) (ts : List Template) :=
  (table g P).length + (ts.map footprint).sum + wave
def generation (g : Graph) (P wave : Nat) (ts : List Template) :=
  2*P + (ts.map visits).sum + storage g P wave ts

theorem sums (ok : CorrectInfo g get) {P ds} (f : fitsTable (g:=g) P h ds) :
    let ts := templates g get h ds
    (ts.map footprint).sum ≤ ds.length * (4+24*h) ∧
    (ts.map visits).sum ≤ ds.length * (1+3*h) := by
  induction ds with
  | nil => simp [templates]
  | cons a l ih =>
    obtain ⟨x,y⟩ := ih (fun b j => f b (by simp [j]))
    obtain ⟨_,_,q,r⟩ := make_ok ok a.band.ref (f a (by simp)).2 a.band.width a.slice
    simp only [templates,List.map_cons,List.sum_cons,List.length_cons,Nat.succ_mul] at *
    omega

theorem program_size (ok : CorrectInfo g get) {P ds} (f : fitsTable (g:=g) P h ds) (wave : Nat) :
    let ts := templates g get h ds
    storage g P wave ts ≤ P + ds.length*(4+24*h) + wave ∧
    generation g P wave ts ≤ 3*P + ds.length*(5+27*h) + wave := by
  obtain ⟨x,y⟩ := sums ok f
  have z : ds.length*(5+27*h) = ds.length*(4+24*h) + ds.length*(1+3*h) := by
    rw [← Nat.mul_add]; congr 1; omega
  simp only [generation,storage,table,List.length_map,List.length_range]
  omega
end Cycle.Seven
