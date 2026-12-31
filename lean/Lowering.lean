import Fusion
namespace Cycle.Seven
open Six

-- A compiled invocation binds a managed offset, not a scratch displacement.
structure Job where
  base : Int
  cut : Pair
  start : Int
  rank : Nat

def atCut (g : Graph) (p : Piece) (j : Job) (r : Nat) :=
  Fits g j.cut j.base r p.es

inductive Matches {α β : Type} (R : α → β → Prop) : List α → List β → Prop where
  | nil : Matches R [] []
  | cons {a j s l} : R a j → Matches R s l → Matches R (a::s) (j::l)

def firstJob (g : Graph) (a : Piece) (j : Job) := a.ok ∧ atCut g a j 0

def snapRun (g : Graph) : List Job → List Nat → RAM → RAM
  | j::l, x::xs,m =>
    let r := snapRun g l xs m
    store (run (link g j.cut.post) j.base r).mem (offset j.cut.edge j.base) x
  | _,_,m => m

def snapSave (js : List Job) (m : RAM) := js.map (fun j => m.data (j.base+j.cut.edge.src))

variable {g : Graph} {js : List Job} {S : Pieces}
theorem snapshot_link (h : Matches (firstJob g) S js)
    (m : RAM) :
    snapRun g js (snapSave js m) m = restore S (save S m) m := by
  induction h with
  | nil => rfl
  | @cons a j s l q _ ih =>
    obtain ⟨ok,b,c,e,d,_,f⟩ := q
    have z := List.eq_nil_of_length_eq_zero d
    subst b
    simp only [List.nil_append] at e
    simp only [snapSave,save,List.map_cons] at ih ⊢
    simp only [snapRun,restore,e,ih,f _]
    -- The start address is supplied by the walk.
    have w := ok.2
    rw [e] at w
    have t : a.s = j.base+j.cut.edge.src := w.1
    rw [t]

def lastJob (g : Graph) (a : Piece) (j : Job) :=
  a.ok ∧ j.start = a.s ∧ j.rank = a.es.length-1 ∧ atCut g a j j.rank

def loadLast (j : Job) (m : RAM) : Option Nat :=
  if j.rank = 0 then none else some (m.data (j.base+j.cut.edge.src))

def putLast (g : Graph) (j : Job) (x : Option Nat) (m : RAM) :=
  let r := (run (link g j.cut.pre) j.base {m with tmp := x.getD m.tmp}).mem
  if j.rank = 0 then r else put r j.start (x.getD 0)

theorem last_link {a j} (h : lastJob g a j) (m : RAM) (x : Option Nat) :
    loadLast j m = slot a m ∧ putLast g j x m = unpack a x m := by
  obtain ⟨ok,s,k,l,t,e,n,pr,_⟩ := h
  rw [e,List.length_append,List.length_cons] at k
  have z : t = [] := List.eq_nil_of_length_eq_zero (by omega)
  subst t
  have r : ring a = closing a.s l (offset j.cut.edge j.base) :: l := by
    simp [ring,e]
  simp only [slot,unpack,r,loadLast,putLast,pr _,s,← n]
  cases l <;> simp [closing,store,offset]

def useSaved (g : Graph) : List Job → List (Option Nat) → RAM → RAM
  | j::l,x::xs,m => useSaved g l xs (putLast g j x m)
  | _,_,m => m

theorem slice_link (h : Matches (lastJob g) S js) (m : RAM) :
    useSaved g js (js.map (fun j => loadLast j m)) m = drain S (buffer S m) m := by
  suffices ∀ r, useSaved g js (js.map (fun j => loadLast j m)) r =
      drain S (buffer S m) r from this m
  induction h with
  | nil => intro; rfl
  | cons a _ ih =>
    intro r
    simp only [List.map_cons,useSaved,buffer,drain,(last_link a m none).1,
      (last_link a r _).2]
    exact ih _

def runSlices (g : Graph) : List (List Job) → RAM → RAM
  | [],m => m
  | js::l,m => runSlices g l (useSaved g js (js.map (fun j => loadLast j m)) m)

theorem slices_link {ss js} (h : Matches (Matches (lastJob g)) ss js) (m : RAM) :
    runSlices g js m = sliced ss m := by
  induction h generalizing m with
  | nil => rfl
  | cons a _ ih => rw [runSlices,slice_link a,sliced,ih]
end Cycle.Seven
