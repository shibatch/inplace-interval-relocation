import Mixed
import Partition7
namespace Cycle.Seven.Checks
open Flow

-- Two calls to the same child in a sequence. The same sequence is
-- used at two widths, with an unreachable high-offset scratch access.
def dag : Graph7
  | 0 => .move .managed (.scratch 10) none
  | 1 => .move (.scratch 10) .managed none
  | 2 => .seq 0 1
  | 3 => .seq 2 2
  | 4 => .loop 3 3 (some 4)
  | 5 => .loop 3 2 (some 7)
  | 6 => .move .managed (.scratch 9000) (some 500)
  | 7 => .loop 6 0 (some 90)
  | 8 => .move .managed .privateWord none
  | _ => .move .privateWord .managed none

def seeds : List (Nat × Nat) := [(4,1),(5,1),(7,1),(8,1),(9,1)]
def flow := compileFlow dag 10 seeds

theorem ordered : Ordered dag 10 := by
  intro i h
  match i with
  | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 => simp [Earlier,dag]
  | n+10 => omega

example : (flow 0).tag = .mixed := by rfl
example : (flow 6).tag = .unused := by rfl
example : (flow 0).calls = 10 := by decide
example : (flow 0).bytes = 52 := by decide
example : measure C dag flow 10 = 22 := by decide
example : measure CD dag flow 10 = 11 := by decide
example : measure CT dag flow 10 = 10 := by decide
example : measure CP dag flow 10 = 1 := by decide
example : measure WD dag flow 10 = 53 := by decide
example : maxRows dag flow 10 = 17 := by decide
example : rootTotal (eval dag (charge C dag)) seeds = 22 :=
  (measure_eq ordered (roots:=seeds) (by simp [seeds]) C).symm.trans (by decide)

-- Large multiplicity with no trace expansion.
def huge : Graph7
  | 0 => .move .managed .managed none
  | _ => .loop 0 1000000000 (some 4096)
example : measure WD huge (compileFlow huge 2 [(1,1)]) 2 = 4096000000000 := by decide

open Tile
def exampleTile (sign : Bool) : Tile.Tile :=
  ⟨3,7,2,fun j => 100*j,sign,by decide,by decide,by decide⟩
def free : List Free := [⟨0,20⟩,⟨4,10⟩]
def room := shared 32 free
example : (planned (exampleTile true) room).map Tile.Tile.b = [3,3,1] := by decide
example : ((planned (exampleTile true) room).map
    (fun t => enabled t room 8 (.fixed 2))) = [true,true,false] := by decide
example : extra room 8 (.fixed 2) (planned (exampleTile false) room) = 12 := by decide
example : extra room 8 .mixed (planned (exampleTile true) room) = 0 := by decide
-- D1 starts exactly at the extra D0 range, outside the destination bands.
def unsafeEnd : Tile.Tile := ⟨2,3,2,fun j => 6*j,false,by decide,by decide,by decide⟩
example : checkBands unsafeEnd = false := by decide
def unsafeOverlap : Tile.Tile := ⟨2,3,2,fun j => 4*j,true,by decide,by decide,by decide⟩
example : checkBands unsafeOverlap = false := by decide
end Cycle.Seven.Checks
