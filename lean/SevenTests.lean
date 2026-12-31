import Lanes7
namespace Cycle.Seven.Tests
open Cycle.Tests Cycle.Examples Cycle.Six

def gr : Graph
  | 0 => .leaf true 0 3
  | 1 => .leaf true 3 2
  | 2 => .cat 0 1
  | 3 => .leaf true 2 1
  | 4 => .cat 2 3
  | 5 => .leaf true 1 0
  | _ => .leaf true 0 1

def firstD : Desc gr :=
  ⟨⟨4,.cat (.cat (.leaf true 0 3) (.leaf true 3 2)) (.leaf true 2 1),1,by decide,
    .cat (j:=2) (l:=3) rfl (by decide) (by decide)
      (.cat (j:=0) (l:=1) rfl (by decide) (by decide) (.leaf rfl) (.leaf rfl))
      (.leaf rfl)⟩,1⟩
def secondD : Desc gr := ⟨⟨5,.leaf true 1 0,1,by decide,.leaf rfl⟩,1⟩
def thirdD : Desc gr := ⟨⟨6,.leaf true 0 1,1,by decide,.leaf rfl⟩,1⟩
def im : Image := ⟨gr,7,3,[firstD,secondD,thirdD],by
  intro d h
  simp only [List.mem_cons,List.not_mem_nil,or_false] at h
  rcases h with rfl|rfl|rfl <;> decide⟩

def front := [[lastAt (im.fetch firstD) 0],[lastAt (im.fetch secondD) 0]]
def tail := [firstAt (im.fetch thirdD) 0,firstAt (im.fetch secondD) 0]
def demo := Program.reuse gr [] front (.final gr [] tail)

theorem certified : Generated 2 rotation demo [im,im] := by
  have t : Trace (residual chunks.flatten) [owed,b] [b,owed] [] :=
    .init (.refl _) (List.Perm.swap _ _ _) rfl
  have j : Matches (Inst im true) chunks front :=
    .cons (Inst.cons (a:=im) (p:=longPath) (last:=true) firstD 0 (by simp [im]) (by simp [Piece.ok,longPath,join,a,c,d,Cycle.Tests.one,Walk]) rfl .nil)
      (.cons (Inst.cons (a:=im) (p:=b) (last:=true) secondD 0 (by simp [im]) (by simp [Piece.ok,b,Cycle.Tests.one,Walk]) rfl .nil) .nil)
  have f : Inst im false [owed,b] tail :=
    Inst.cons (a:=im) (p:=owed) (last:=false) thirdD 0 (by simp [im]) (by simp [Piece.ok,owed,Cycle.Tests.one,Walk]) rfl
      (Inst.cons (a:=im) (p:=b) (last:=false) secondD 0 (by simp [im]) (by simp [Piece.ok,b,Cycle.Tests.one,Walk]) rfl .nil)
  exact .reuse im (by simp [RealOnly,rotation]) stoppedRotation (.refl _) (by simp [chunks])
    .nil j (.final im t (by decide) .nil f)

example (m) : (execute demo m).data = (finishMem m).data :=
  same_as_six (valid_complete rot_valid) (by simp [RealOnly,rotation]) (assembled certified) (twoStages m)
example : [0,1,2,3].map (execute demo Examples.initial).data = [1,2,3,0] := by decide
example : widths (layout 12288 4096) = [4096,4096,4096] := by decide
example : widths (layout 12289 4096) = [4096,4096,4096,1] := by decide
example : (compile g Cycle.Plan.Tests.table 4 4 2).visits = 4 := by decide
example : (compile g Cycle.Plan.Tests.table 4 4 2).edge = ⟨2,1,true⟩ := by decide
end Cycle.Seven.Tests
