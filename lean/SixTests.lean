import Accounting
import Progress
namespace Cycle.Six
open Cycle.Tests Cycle.Examples

-- Virtual starts are saved even if no outgoing store will be issued.
theorem openStop : Trace (realInput++virtualInput) [a,artificial] [artificial,a] [] :=
  .init (.refl _) (List.Perm.swap _ _ _) rfl
example : (snapCost [a,artificial] [] Examples.initial).scratch = 2 := by decide
example : (snapCost [a,artificial] [] Examples.initial).managed = 1 := by decide
example : (snapshot [a,artificial] [] Examples.initial).data 3 = 0 := by decide
example : (snapshot [a,artificial] [] Examples.initial).data 0 = 0 := by decide

def longPath := join (join a d) c
theorem stoppedRotation : Trace rotation [longPath,b] [b,longPath] [] := by
  have t : Trace rotation [a,b,c,d] [b,c,d,a] [] :=
    .init (.refl _) (List.perm_append_comm (l₁:=[a]) (l₂:=[b,c,d])) rfl
  have t1 := Trace.splice (l:=[]) (a:=[a]) (r:=[b,c]) (b:=[d]) (u:=[b,c]) (w:=[])
    t rfl (by decide)
  exact Trace.splice (l:=[]) (a:=[join a d]) (r:=[b]) (b:=[c]) (u:=[b]) (w:=[])
    t1 rfl (by decide)

def chunks : Slices := [[longPath],[b]]
def owed := Tests.one 0 1
def mid (m) := doStage chunks [] m
def finishMem (m) := snapshot [owed,b] [] (mid m)
theorem twoStages (m) :
    Execute 2 rotation m (finishMem m) ⟨5,3,2⟩ 1 2 := by
  have t : Trace (residual chunks.flatten) [owed,b] [b,owed] [] :=
    .init (.refl _) (List.Perm.swap _ _ _) rfl
  exact Execute.reuse chunks stoppedRotation (.refl _) (by simp [chunks])
    (Execute.final (m:=mid m) t (by decide))
example : [0,1,2,3].map (mid Examples.initial).data = [2,1,3,0] := by decide
example : [0,1,2,3].map (finishMem Examples.initial).data = [1,2,3,0] := by decide
example : (doStage [[b],[longPath]] [] Examples.initial).data = (mid Examples.initial).data := by
  exact (slice_independence (ss:=[[b],[longPath]]) (ts:=chunks)
    (valid_complete rot_valid) stoppedRotation (List.Perm.swap _ _ _) (.refl _) Examples.initial).1

-- A residual identity must disappear: its provisional store is already final.
def loop := join (join (join a d) c) b
example : residual [loop] = [] := by decide
example : [0,1,2,3].map (doStage [[loop]] [] Examples.initial).data = [1,2,3,0] := by decide
end Cycle.Six
