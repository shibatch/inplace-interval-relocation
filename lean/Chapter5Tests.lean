import Bridge
import Regression
namespace Cycle.Plan.Tests
open Cycle.Examples

-- Reuse the earlier index-addressed, two-pass 1+3 exchange.
def input : Input := [⟨0,3,1⟩,⟨1,0,3⟩]
def A : Label := ⟨1,Cycle.Examples.short.p⟩
def B : Label := ⟨3,long.p⟩
def C : Label := ⟨1,combined.p⟩
def W : Label := ⟨1,remnant.p⟩
def Z : Label := ⟨1,out.p⟩

theorem plan : Run [A,B] [] [Z] 1 1 2 6 := by
  have u : Run [A,B] [A,B] [] 1 0 0 2 := Run.init (input:=[A,B])
  have v : Run [A,B] [B,A] [] 1 0 0 2 := u.perm (List.Perm.swap _ _ _)
  have w : Run [A,B] [W,C] [] 1 1 0 4 :=
    Run.step (w:=B) (a:=A) (l:=[]) (t:=[]) true v (by decide) (by decide)
  have z : Run [A,B] [Z] [] 1 1 1 5 :=
    Run.tie (w.perm (List.Perm.swap _ _ _)) (by rfl)
  exact z.emit

theorem four : ∃ q, Run (scaleList 4 [A,B]) []
    [scaleLabel 4 Z] q 1 2 6 := by
  obtain ⟨q,_,t⟩ := scale_run (k:=4) (by decide) plan
  exact ⟨q,t⟩

example : moved (grow 4 input) = 16 := by decide
example : ht (scaleP 4 Z.p) = 4 := by decide
example : expand (scaleP 4 Z.p) 2 =
    [⟨2,14,true⟩,⟨14,10,true⟩,⟨10,6,true⟩,⟨6,2,true⟩] := by decide
def table (i : Nat) := match i with
  | 0 | 1 => 1
  | 2 => 2
  | 3 => 3
  | _ => 4
example : query g table 4 ⟨4,0,2⟩ = some ⟨2,1,true⟩ := by decide
example : query (fun i => scaleR 4 (g i)) table 4 ⟨4,2,2⟩ =
    some ⟨10,6,true⟩ := by decide
example : query g table 2 ⟨4,0,2⟩ = none := by decide
example : virtuals (grow 4 [⟨0,3,1⟩]) = grow 4 (virtuals [⟨0,3,1⟩]) := virtual_scale (by decide) _
example : normalize (grow 4 input) = grow 4 (normalize input) := norm_scale (by decide) _
#guard (virtuals (grow 4 [⟨0,3,1⟩])).map (fun m => (m.s,m.d,m.w)) == [(12,0,4)]
#guard (normalize (grow 4 [⟨1,5,2⟩,⟨0,4,1⟩,⟨3,3,1⟩])).map (fun m => (m.s,m.d,m.w)) == [(0,16,12)]
example : quotient 12 4 = 2 := by decide
example : left 13 [⟨2,A.p⟩,⟨3,B.p⟩] = 1 := by decide
example : fresh 13 5 0 [⟨2,A.p⟩,⟨3,B.p⟩] = 6 := by decide
end Cycle.Plan.Tests
#print axioms Cycle.Plan.Tests.plan
#print axioms Cycle.Plan.Tests.four
