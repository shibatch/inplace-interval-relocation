import Guarantees
import Examples

namespace Cycle.Tests
open Cycle.Examples
def one (x y : Int) (r : Bool := true) : Piece := ⟨x,y,[⟨x,y,r⟩]⟩
def a := one 0 3
def b := one 1 0
def c := one 2 1
def d := one 3 2
def rotation : ES := [⟨0,3,true⟩,⟨1,0,true⟩,⟨2,1,true⟩,⟨3,2,true⟩]

theorem rot_valid : Completion rotation [] := by
  constructor
  · simp [rotation]
  · simp
  · simp [rotation]
  · simp [rotation,srcs]
  · exact (List.perm_append_comm (l₁:=[3]) (l₂:=[0,1,2])).symm

-- Two elementary contractions, then an equal-width merge and emission.
-- The existing DAG uses a *single* repetition for the first two steps.
theorem rot_trace : Trace rotation [] [] (calls [out]) := by
  have t : Trace rotation [a,b,c,d] [b,c,d,a] [] :=
    .init (.refl _) (List.perm_append_comm (l₁:=[a]) (l₂:=[b,c,d])) rfl
  have t1 := Trace.splice (l:=[]) (a:=[a]) (r:=[b,c]) (b:=[d]) (u:=[b,c]) (w:=[])
    t rfl (by decide)
  have t2 := Trace.splice (l:=[]) (a:=[join a d]) (r:=[b]) (b:=[c]) (u:=[b]) (w:=[])
    t1 rfl (by decide)
  have t3 := Trace.splice (l:=[]) (a:=[join (join a d) c]) (r:=[]) (b:=[b]) (u:=[]) (w:=[])
    t2 rfl (by decide)
  exact Trace.emit (S:=[]) (D:=[]) (a:=[join (join (join a d) c) b])
    (label:=calls [out]) t3 (by decide) (by decide)

example (m : RAM) : (play (program [out]) m).mem.data 2 = m.data 3 :=
  ((main_guarantee rot_valid rot_trace).1 m).1 ⟨3,2,true⟩ (by simp [rotation])

def realInput : ES := [⟨0,3,true⟩]
def virtualInput : ES := [⟨3,0,false⟩]
def artificial := one 3 0 false

theorem part_valid : Completion realInput virtualInput := by
  constructor
  · simp [realInput]
  · simp [virtualInput]
  · simp [realInput]
  · simp [realInput,virtualInput,srcs]
  · exact List.Perm.swap 3 0 []

theorem part_trace : Trace (realInput++virtualInput) [] [] (calls [openGroup]) := by
  have t : Trace (realInput++virtualInput) [a,artificial] [artificial,a] [] :=
    .init (.refl _) (List.Perm.swap _ _ _) rfl
  have m := Trace.splice (l:=[]) (a:=[a]) (r:=[]) (b:=[artificial]) (u:=[]) (w:=[])
    t rfl (by decide)
  exact Trace.emit (S:=[]) (D:=[]) (a:=[join a artificial]) (label:=calls [openGroup])
    m (by decide) (by decide)

example (m : RAM) : (play (program [openGroup]) m).mem.data 3 = m.data 0 :=
  ((main_guarantee part_valid part_trace).1 m).1 ⟨0,3,true⟩ (by simp [realInput])

example (m : RAM) (x : Int) (hx : x ≠ 3) :
    (play (program [openGroup]) m).mem.data x = m.data x :=
  ((main_guarantee part_valid part_trace).1 m).2.1 x (by simpa [realInput,dsts])
end Cycle.Tests

#print axioms Cycle.Tests.rot_trace
#print axioms Cycle.Tests.part_trace
