import TwoRows
import DepthFirst
import Chapter5Tests
namespace Cycle.Plan

-- At a strict boundary the winning side still exposes its shortened
-- winner. If the next comparison is strict it must now lose.
theorem switch_side (w ls t s) (pos : 0 < w.w) (b : 0 < span ls) :
    ∃ a tail, splice w ls (editAll s w (span ls) 0 ls) t = a::tail ∧
      (left w.w ls = a.w ∨ left w.w ls < a.w) := by
  have h := stopped w ls _ t s pos b rfl
  generalize eq : splice w ls (editAll s w (span ls) 0 ls) t = v at h ⊢
  cases v with
  | nil =>
    unfold splice at eq
    simp at eq
  | cons a l =>
    change left w.w ls ≤ a.w at h
    exact ⟨a,l,rfl,by omega⟩

-- Sort tagged physical and virtual moves together, then expose the right end.
def tagged (ms : Input) :=
  ms.map (fun a => (true,a)) ++ (virtuals ms).map (fun a => (false,a))
def initialRow (top : Bool) (ms : Input) :=
  (((tagged ms).mergeSort (fun a b => decide (key top a.2 ≤ key top b.2))).map
    (fun a => asLeaf a.1 a.2)).reverse

theorem initial_perm (top ms) : (initialRow top ms).Perm (initLabels ms) := by
  unfold initialRow
  apply List.Perm.trans (List.reverse_perm _)
  have h := (List.mergeSort_perm (tagged ms)
    (fun a b => decide (key top a.2 ≤ key top b.2))).map (fun a => asLeaf a.1 a.2)
  simpa [tagged,initLabels,Function.comp_def] using h

theorem sorted_start (ms) : Schedule (initLabels ms)
    (initialRow true ms,initialRow false ms) [] 0 0 (initLabels ms).length :=
  .start (initial_perm _ _) (initial_perm _ _)

theorem theorem3_rows {ms rows z i d P L} (v : validWidths L (normalize ms))
    (run : Schedule (initLabels (normalize ms)) rows z i d P)
    {a p} (ha : a ∈ rows.1 ++ rows.2 ++ z) (hp : Below p a.p)
    {g cnt j} (ann : Annotated g cnt) (ref : At g j p) (x : Int) :
    ht p ≤ 1 + 85*ms.length*bits L ∧
    (∀ r < edges p, query g cnt (ht p) ⟨j,x,r⟩ = (expand p x)[r]?) ∧
    (∀ r n, r+n ≤ edges p →
      ∃ k ≤ n * ht p, DFS.Trace g cnt (ht p) (DFS.push ⟨j,x,r⟩ n [])
        (((expand p x).drop r).take n) k) :=
  ⟨(theorem2_rows v run).2 a ha p hp,fun _ ok => rank_exact ann ref _ ok (Nat.le_refl _),
    DFS.dfs ann ref x⟩

namespace Tests
open Cycle.Examples
theorem two_rows : Schedule [A,B] ([],[]) [Z] 1 2 6 := by
  have u : Schedule [A,B] ([B,A],[A,B]) [] 0 0 2 :=
    Schedule.start (List.Perm.swap _ _ _) (List.Perm.refl _)
  have v : Schedule [A,B] ([W,C],[C,W]) [] 1 0 4 :=
    Schedule.strict (s:=true) (w:=B) (a:=A) (l:=[]) (t:=[]) (x:=[A]) (y:=[C])
      u (by decide) ⟨[(A,C)],List.Perm.refl _,rfl,rfl⟩
  have w : Schedule [A,B] ([Z],[Z]) [] 1 1 5 :=
    Schedule.tie (a:=W) (b:=C) (x:=[]) (y:=[]) (u:=[]) (v:=[]) v rfl
  exact w.emit

-- Test consumer, deliberately outside the lazy iterator.
def collect (graph : Graph) (counts : Nat → Nat) : Nat → DFS.Stack → Option (List Edge)
  | _, [] => some []
  | 0, _::_ => none
  | k+1, h::t =>
    let e := DFS.tick graph counts (h::t)
    (collect graph counts k e.2).map (e.1.toList ++ ·)

example : collect g table 12 (DFS.push ⟨4,0,1⟩ 3 []) =
    some [⟨3,2,true⟩,⟨2,1,true⟩,⟨1,0,true⟩] := by decide
example : collect g table 0 (DFS.push ⟨4,0,4⟩ 0 []) = some [] := by decide

-- Start inside copy 1 of a two-edge pattern and cross into copy 2.
def repeated : Graph
  | 0 => .leaf true 0 1
  | 1 => .leaf false 1 2
  | 2 => .cat 0 1
  | _ => .rep 2 99 10 (-2)
example : collect repeated (fun i => if i = 3 then 200 else table i) 9 (DFS.push ⟨3,0,3⟩ 3 []) =
    some [⟨9,10,false⟩,⟨6,7,true⟩,⟨7,8,false⟩] := by decide

-- An incomplete pass with two losers, followed by a change of side.
def f : Label := ⟨4,.leaf true 5 0⟩
def j : Label := ⟨2,.leaf true 0 7⟩
def k : Label := ⟨3,.leaf true 2 4⟩
def f' : Label := {f with w := 2}
def j' := edit true f j 5 0
def k' : Label := {k with w := 1}
def f'' := edit false k f' 2 0

theorem alternating :
    Schedule [f,k,j] ([f'',k',j'],[k',j',f'']) [] 2 0 7 := by
  have u : Schedule [f,k,j] ([f,k,j],[j,k,f]) [] 0 0 3 :=
    Schedule.start (List.Perm.refl _) (List.reverse_perm [f,k,j])
  have v : Schedule [f,k,j] ([f',k,j'],[k,j',f']) [] 1 0 5 :=
    Schedule.strict (s:=true) (w:=f) (a:=j) (l:=[k]) (t:=[]) (x:=[k,j]) (y:=[k,j'])
      u (by decide) ⟨[(k,k),(j,j')],List.Perm.swap _ _ _,rfl,rfl⟩
  exact Schedule.strict (s:=false) (w:=k) (a:=f') (l:=[]) (t:=[j'])
    (x:=[j',f']) (y:=[j',f'']) v (by decide)
    ⟨[(j',j'),(f',f'')],List.Perm.swap _ _ _,rfl,rfl⟩
end Tests
end Cycle.Plan
