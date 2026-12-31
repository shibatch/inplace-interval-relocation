import Capacity
namespace Cycle.Seven.Tile
-- Split a single scalar iteration sequence at an arbitrary tile boundary.
-- In particular the low address of a negative-stride subtile shifts.
def subTile (t : Tile) (off n : Nat) : Tile :=
  {t with b := n+1,nonempty := Nat.succ_pos _,base := fun j =>
    t.base j + ((if t.neg then t.b-(off+(n+1)) else off)*t.w : Nat)}

theorem shifted (t : Tile) (off n i j : Nat) (z : off+(n+1) ≤ t.b) (a : i < n+1) :
    (subTile t off n).narrow i j = t.narrow (off+i) j := by
  have ar : (if t.neg then t.b-(off+(n+1)) else off) + (subTile t off n).index i =
      t.index (off+i) := by
    cases e : t.neg <;> simp [Tile.index,subTile,e] <;> omega
  have q := congrArg (fun x => x*t.w) ar
  simp only [Nat.add_mul] at q
  have e : (subTile t off n).stride = t.stride := rfl
  simp only [Tile.narrow,Tile.operand,Tile.start,e]
  simp only [subTile] at *
  split <;> congr 1 <;> omega

def rows (t : Tile) (off n : Nat) :=
  (List.range n).flatMap (fun i => (List.range t.k).map (t.narrow (off+i)))

theorem split_rows (t : Tile) (off n m : Nat) :
    rows t off (n+m) = rows t off n ++ rows t (off+n) m := by
  simp only [rows,List.range_add,List.flatMap_append,List.flatMap_map,Nat.add_assoc]

def partition (t : Tile) (off : Nat) : List Nat → List Tile
  | [] => []
  | 0::l => partition t off l
  | (n+1)::l => subTile t off n :: partition t (off+(n+1)) l

theorem partition_ok (t : Tile) (off : Nat) (l : List Nat) (fit : off+l.sum ≤ t.b) :
    (partition t off l).flatMap Tile.scalar = rows t off l.sum := by
  induction l generalizing off with
  | nil => simp [partition,rows]
  | cons n l ih =>
    rw [List.sum_cons] at fit ⊢
    cases n with
    | zero => simpa [partition] using ih off (by omega)
    | succ n =>
      rw [partition,List.flatMap_cons,ih _ (by omega),split_rows]
      congr 1
      change (List.range (n+1)).flatMap _ = _
      unfold rows
      rw [List.flatMap_def,List.flatMap_def]
      apply congrArg List.flatten
      apply List.map_congr_left
      intro i h
      apply List.map_congr_left
      intro j _
      exact shifted t off n i j (by omega) (List.mem_range.mp h)

def planned (t : Tile) (f : Free) :=
  partition t 0 (widths (layout t.b (max 1 (capacity f t.w))))

theorem loop_ok (t : Tile) (K fs limit tag m) :
    let r := runTiles (shared K fs) limit tag (planned t (shared K fs)) m
    r.data = applyList t.scalar m.data ∧
    (∀ x : Int, (x < 0 ∨ (K:Int) ≤ x ∨ ∃ f ∈ fs, ¬Free.contains f x) → r.scratch x = m.scratch x) ∧
    r.privateWord = m.privateWord := by
  let f := shared K fs
  let l := widths (layout t.b (max 1 (capacity f t.w)))
  have e : l.sum = t.b := (coverage _ _ (by omega)).1
  have h := partition_ok t 0 l (by omega)
  rw [e] at h
  have a := all_tiles K fs limit tag (planned t f) m
  change (planned t f).flatMap Tile.scalar = rows t 0 t.b at h
  rw [h] at a
  simpa [rows,Tile.scalar] using a
end Cycle.Seven.Tile
