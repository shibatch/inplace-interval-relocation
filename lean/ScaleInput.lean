import Sweep
namespace Cycle.Plan
def grow (k : Nat) (ms : Input) := ms.map (Move.scale k)
def zoom (k : Nat) (z : Span) := Span.mk (k*z.atPos) (k*z.len)

variable {k : Nat}

theorem keq (hk : 0 < k) (x y : Nat) : k*x = k*y ↔ x = y :=
  ⟨Nat.mul_left_cancel hk,fun e => by rw [e]⟩

theorem fuse_scale (hk : 0 < k) (ms) : fuse (grow k ms) = grow k (fuse ms) := by
  unfold grow
  induction ms with
  | nil => rfl
  | cons a xs ih =>
    simp only [List.map_cons,fuse,ih]
    cases f : fuse xs with
    | nil => rfl
    | cons b bs =>
      simp only [List.map_cons,Move.scale,← Nat.mul_add,keq hk]
      split <;> simp [Move.scale,Nat.mul_add]

theorem norm_scale (hk : 0 < k) (ms) :
    normalize (grow k ms) = grow k (normalize ms) := by
  have filt : (grow k ms).filter (fun a => decide (a.s ≠ a.d)) =
      grow k (ms.filter (fun a => decide (a.s ≠ a.d))) := by
    induction ms with
    | nil => rfl
    | cons a ms ih =>
      unfold grow at *
      simp only [List.map_cons,List.filter_cons,ih]
      simp [Move.scale,keq hk,ne_eq,apply_ite (List.map _)]
  have ord (l) : normOrder (grow k l) = grow k (normOrder l) := by
    unfold normOrder grow
    symm
    apply List.map_mergeSort
    intros; simp [Move.scale,Nat.mul_le_mul_left_iff hk]
  unfold normalize
  rw [filt,ord,fuse_scale hk]

theorem sorted_scale (hk : 0 < k) (ms) :
    sorted (grow k ms) = (sorted ms).map (k*·) := by
  have eq : endpoints (grow k ms) = (endpoints ms).map (k*·) := by
    unfold grow
    induction ms with
    | nil => rfl
    | cons a l ih => simp [endpoints,ih,Move.scale,Nat.mul_add]
  unfold sorted
  rw [eq]
  symm
  apply List.map_mergeSort
  intros; simp [Nat.mul_le_mul_left_iff hk]

theorem covers_scale (hk : 0 < k) (ms s x y) :
    covers (grow k ms) s (k*x) (k*y) = covers ms s x y := by
  cases s <;> simp [covers,grow,List.any_map,Function.comp_def,Move.scale,
    ← Nat.mul_add,Nat.mul_le_mul_left_iff hk]

theorem cell_scale (hk : 0 < k) (ms s e) :
    cells (grow k ms) s (e.map (k*·)) = (cells ms s e).map (zoom k) := by
  induction e with
  | nil => rfl
  | cons x xs ih =>
    cases xs with
    | nil => rfl
    | cons y ys =>
      simp only [List.map_cons] at ih
      simp only [List.map_cons,cells,ih,Nat.mul_lt_mul_left hk,covers_scale hk]
      split <;> simp [zoom,Nat.mul_sub]

theorem pair_scale (hk : 0 < k) (n as bs) :
    pair n (as.map (zoom k)) (bs.map (zoom k)) = grow k (pair n as bs) := by
  unfold grow
  induction n generalizing as bs with
  | zero => rfl
  | succ n ih =>
    cases as with
    | nil => rfl
    | cons a as =>
      cases bs with
      | nil => rfl
      | cons b bs =>
        simp only [List.map_cons,pair,zoom,Nat.mul_lt_mul_left hk]
        split
        · have z := ih as (⟨b.atPos+a.len,b.len-a.len⟩::bs)
          simp only [List.map_cons,zoom,Nat.mul_add,Nat.mul_sub] at z
          simp only [List.map_cons,Move.scale,z]
        · split
          · have z := ih (⟨a.atPos+b.len,a.len-b.len⟩::as) bs
            simp only [List.map_cons,zoom,Nat.mul_add,Nat.mul_sub] at z
            simp only [List.map_cons,Move.scale,z]
          · rw [ih]; rfl

theorem virtual_scale (hk : 0 < k) (ms) :
    virtuals (grow k ms) = grow k (virtuals ms) := by
  simp only [virtuals, sorted_scale hk,List.length_map,cell_scale hk,pair_scale hk]
end Cycle.Plan
