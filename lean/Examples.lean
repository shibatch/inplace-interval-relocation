import Replay
namespace Cycle.Examples
def initial : RAM := ⟨fun x => x.toNat, 0⟩

-- Exchange one unit and three units. The long interval wins two
-- source-row passes. Table index 1 is referenced by both rows 2 and 4.
def g : Graph
  | 0 => .leaf true 0 3
  | 1 => .leaf true 1 0
  | 2 => .rep 1 1 2 (-1)
  | 3 => .cat 0 2
  | _ => .cat 3 1

def short : Band g := ⟨0,.leaf true 0 3,1,by decide,.leaf rfl⟩
def long : Band g := ⟨1,.leaf true 1 0,3,by decide,.leaf rfl⟩
def remnant : Band g := {long with width := 1, positive := by decide}
def combined : Band g :=
  ⟨3,.cat short.p (.rep long.p 1 2 (-1)),1,by decide,
    .cat (j:=0) (l:=2) rfl (by decide) (by decide) short.ref
      (.rep (j:=1) rfl (by decide) long.ref)⟩
def out : Band g :=
  ⟨4,.cat combined.p remnant.p,1,by decide,
    .cat (j:=3) (l:=1) rfl (by decide) (by decide) combined.ref remnant.ref⟩

theorem exchange : History g 4 [] [out] := by
  have s : History g 4 [short,long] [] := by
    apply History.start _ 0
    · intro x hx
      simp at hx
      rcases hx with rfl | rfl
      · exact ⟨true,0,3,rfl⟩
      · exact ⟨true,1,0,rfl⟩
    · rfl
    · rfl
    · decide
  have t : History g 4 [combined,remnant] [] :=
    s.update (ys:=[combined,remnant])
      (phase_update short long combined remnant true 1 3 1 1 rfl rfl rfl rfl)
  exact (t.update (ys:=[out]) (.merge out rfl rfl rfl)).emit

def values (r : Result) := [r.mem.data 0,r.mem.data 1,r.mem.data 2,r.mem.data 3]
example : values (execute [out] initial) = [1,2,3,0] := by decide
example : (execute [out] initial).count = 4 := (verified_cycle exchange initial).1

-- A partial relocation 0 -> 3. The artificial edge 3 -> 0 is skipped.
def gp : Graph
  | 0 => .leaf true 0 3
  | 1 => .leaf false 3 0
  | _ => .cat 0 1
def left : Band gp := ⟨0,.leaf true 0 3,1,by decide,.leaf rfl⟩
def right : Band gp := ⟨1,.leaf false 3 0,1,by decide,.leaf rfl⟩
def openGroup : Band gp :=
  ⟨2,.cat left.p right.p,1,by decide,
    .cat (j:=0) (l:=1) rfl (by decide) (by decide) left.ref right.ref⟩
theorem openPlan : History gp 1 [] [openGroup] := by
  have s : History gp 1 [left,right] [] := by
    apply History.start _ 1
    · intro x hx
      simp at hx
      rcases hx with rfl | rfl
      · exact ⟨true,0,3,rfl⟩
      · exact ⟨false,3,0,rfl⟩
    · rfl
    · rfl
    · decide
  exact (s.update (ys:=[openGroup]) (.merge openGroup rfl rfl rfl)).emit
example : values (execute [openGroup] initial) = [0,1,2,0] := by decide
example : (execute [openGroup] initial).count = 1 := (verified_cycle openPlan initial).1

-- Mirrored rotation, with a positive stride and a virtual cut at the
-- end of the path. Only the real edges 0->1,1->2,2->3 write.
def mirror : Path :=
  .cat (.leaf true 0 1)
    (phasePath false (.leaf false 3 0) (.leaf true 0 1) 1 3 1 1)
example : values (run (lane mirror) 0 initial) = [0,0,1,2] := by decide
example : (run (lane mirror) 0 initial).count = 3 := by decide

-- A cut with nonempty prefix and suffix, as on p.1.
def abcde : Path :=
  .cat (.cat (.leaf true 0 3) (.leaf true 3 1))
    (.cat (.leaf true 1 4) (.cat (.leaf false 4 2) (.leaf true 2 0)))
example : (List.range 5).map (fun (i : Nat) => (run (lane abcde) 0 initial).mem.data i)
    = [2,3,2,0,1] := by decide
end Cycle.Examples
