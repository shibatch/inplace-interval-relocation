import Partition7
import Mixed
namespace Cycle.Seven.Tile
open Tile
-- Record the lengths of the managed and external writes actually issued
-- by the two paths through the tile dispatcher.
def profile (f : Free) (limit : Nat) (tag : Width) (t : Tile) : List Nat × List Nat :=
  if enabled t f limit tag then (t.middle.map Copy.w ++ [t.len], [t.len])
  else (t.scalar.map Copy.w, [])

def log (f : Free) (limit : Nat) (tag : Width) (ts : List Tile) :=
  (ts.flatMap fun t => (profile f limit tag t).1,
   ts.flatMap fun t => (profile f limit tag t).2)

theorem issued_sizes (l : List Copy) : (l.map Copy.w).sum = writesList l := by
  induction l <;> simp_all [writesList]
theorem add_sum (l r : List Nat) : (l++r).sum = l.sum + r.sum := by
  induction l <;> simp_all [Nat.add_assoc]

theorem bill (f limit tag t) :
    let p := profile f limit tag t
    p.1.sum = t.k*t.len ∧
    p.2.sum = (if enabled t f limit tag then t.len else 0) ∧
    p.1.length + p.2.length = (if enabled t f limit tag then t.k+1 else t.b*t.k) := by
  obtain ⟨u,v,r,s⟩ := t.accounting
  unfold profile
  split <;> simp_all [issued_sizes,add_sum] <;> omega

theorem ledger (f limit tag ts) :
    (log f limit tag ts).1.sum = writesList (ts.flatMap Tile.scalar) ∧
    (log f limit tag ts).2.sum = extra f limit tag ts := by
  induction ts with
  | nil => simp [log,extra,writesList]
  | cons t l ih =>
    obtain ⟨a,b,_⟩ := bill f limit tag t
    have e := t.accounting.2.2.1
    simp only [log,extra,List.flatMap_cons,List.map_cons,List.sum_cons,add_sum,
      writes_append,a,b,e] at *
    exact ⟨by rw [ih.1],by rw [ih.2]⟩

theorem protected_space {f limit tag t} (act : enabled t f limit tag = true) :
    2 ≤ t.b ∧ t.k ≤ limit ∧ f.lo + t.len ≤ f.hi ∧ tag = .fixed t.w := by
  cases tag <;> simp [enabled] at act
  have a := (Nat.le_div_iff_mul_le t.width).mp act.1.2.2.2
  have z := Nat.mul_pos t.nonempty t.width
  unfold Tile.len
  exact ⟨act.1.2.2.1,act.1.2.1,by omega,by rw [act.1.1]⟩

theorem site_width {g n roots i t f limit} (o : Flow.Ordered g n)
    (v : ∀ p ∈ roots, p.1 < n) (h : i < n)
    (act : enabled t f limit (Flow.compileFlow g n roots i).tag = true) :
    Flow.Seen g roots i t.w ∧ ∀ x, Flow.Seen g roots i x → x = t.w :=
  (Flow.fixed o v h).mp (protected_space act).2.2.2

theorem budget {K I m u st total Q}
    (v : Valid I) (live : Six.RealOnly I) (h : Six.Execute K I m u st total Q)
    (fs limit tag ts Hc) :
    st.managed + (st.scratch+(log (shared K fs) limit tag ts).2.sum+Hc) ≤
      I.length + 2*total + Q + extra (shared K fs) limit tag ts + Hc := by
  rw [(ledger _ _ _ _).2]
  exact (extended v live h _ _).1
end Cycle.Seven.Tile
