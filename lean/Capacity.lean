import Blocking
import Metrics
namespace Cycle.Seven.Tile
def separate (s : Int) (w : Nat) (d : Int) (n : Nat) :=
  decide (s+w ≤ d ∨ d+n ≤ s)

theorem sep_ok {s d w n} (z : separate s w d n = true) (x)
    (a : region s w x) : ¬region d n x := by
  have := of_decide_eq_true z
  unfold region at *
  omega

def farStart (t : Tile) := if t.neg then t.base 0 - t.w else t.base 0 + t.len
def checkBands (t : Tile) :=
  (List.range t.k).all fun j =>
    (decide (j=0) || separate (t.base j) t.len (farStart t) t.w) &&
    (List.range t.k).all fun l =>
      decide (j=l) || separate (t.base j) t.len (t.base l) t.len

theorem checked {t : Tile} (z : checkBands t = true) : t.Safe := by
  simp only [checkBands,List.all_eq_true,List.mem_range,Bool.and_eq_true,Bool.or_eq_true,
    decide_eq_true_eq] at z
  exact ⟨fun j h l p ne => sep_ok (((z j h).2 l p).resolve_left ne),
    fun j h ne => sep_ok ((z j h).1.resolve_left ne)⟩

structure Free where
  lo : Nat
  hi : Nat
def Free.contains (f : Free) (x : Int) := f.lo ≤ x ∧ x < f.hi
def intersect (f g : Free) : Free := ⟨max f.lo g.lo,min f.hi g.hi⟩
def shared (K : Nat) : List Free → Free
  | [] => ⟨0,K⟩
  | f::fs => intersect f (shared K fs)

theorem shared_iff (K fs x) :
    (shared K fs).contains x ↔ 0 ≤ x ∧ x < K ∧ ∀ f ∈ fs, Free.contains f x := by
  induction fs with
  | nil => simp [shared,Free.contains]
  | cons f fs ih =>
    have b (a b : Free) : (intersect a b).contains x ↔ a.contains x ∧ b.contains x := by
      simp [intersect,Free.contains]; omega
    rw [shared,b,ih,List.forall_mem_cons]
    exact ⟨fun ⟨p,u,v,q⟩ => ⟨u,v,p,q⟩,fun ⟨u,v,p,q⟩ => ⟨p,u,v,q⟩⟩

def capacity (f : Free) (w : Nat) := (f.hi-f.lo)/w
theorem largest (f : Free) (w : Nat) (pos : 0 < w) :
    capacity f w * w ≤ f.hi-f.lo ∧
    ∀ n, n*w ≤ f.hi-f.lo → n ≤ capacity f w :=
  ⟨Nat.div_mul_le_self _ _,fun _ h => (Nat.le_div_iff_mul_le pos).mpr h⟩

-- The caller supplies the still-free interval of each site. This test
-- guards a particular tile, including a possible shorter last tile.
def enabled (t : Tile) (f : Free) (limit : Nat) (tag : Width) : Bool :=
  match tag with
  | .fixed w => decide (t.w = w ∧ t.k ≤ limit ∧ 2 ≤ t.b ∧ t.b ≤ capacity f t.w) && checkBands t
  | _ => false

def issue (t : Tile) (f : Free) (limit : Nat) (tag : Width) (m : Memory) : Memory :=
  if enabled t f limit tag then t.blocked f.lo m else {m with data := applyList t.scalar m.data}

theorem issued (t : Tile) (f : Free) (limit : Nat) (tag : Width) (m : Memory) :
    (issue t f limit tag m).data = applyList t.scalar m.data ∧
    (∀ x, ¬ f.contains x → (issue t f limit tag m).scratch x = m.scratch x) ∧
    (issue t f limit tag m).privateWord = m.privateWord := by
  unfold issue
  split
  · rename_i h
    cases tag <;> simp only [enabled,Bool.and_eq_true,decide_eq_true_eq] at h
    · contradiction
    · refine ⟨t.equivalent (checked h.2) _ _,?_,rfl⟩
      intro x hx
      apply t.outside
      have q := (Nat.le_div_iff_mul_le t.width).mp h.1.2.2.2
      unfold Free.contains at hx
      unfold region Tile.len
      omega
    · contradiction
  · exact ⟨rfl,fun _ _ => rfl,rfl⟩

def runTiles (f : Free) (limit : Nat) (tag : Width) : List Tile → Memory → Memory
  | [],m => m
  | t::ts,m => runTiles f limit tag ts (issue t f limit tag m)

theorem all_tiles (K fs limit tag ts m) :
    let r := runTiles (shared K fs) limit tag ts m
    r.data = applyList (ts.flatMap Tile.scalar) m.data ∧
    (∀ x : Int, (x < 0 ∨ (K:Int) ≤ x ∨ ∃ f ∈ fs, ¬Free.contains f x) → r.scratch x = m.scratch x) ∧
    r.privateWord = m.privateWord := by
  have app (a b : List Copy) (d) :
      applyList (a++b) d = applyList b (applyList a d) := by
    induction a generalizing d <;> simp_all only [applyList,List.nil_append,List.cons_append]
  induction ts generalizing m with
  | nil => exact ⟨rfl,fun _ _ => rfl,rfl⟩
  | cons t ts ih =>
    obtain ⟨j,k,l⟩ := issued t (shared K fs) limit tag m
    obtain ⟨a,b,c⟩ := ih (issue t (shared K fs) limit tag m)
    simp only [runTiles,List.flatMap_cons,app,a,j,c,l]
    refine ⟨trivial,?_,trivial⟩
    intro x h
    rw [b x h,k]
    rw [shared_iff]
    rintro ⟨p,q,v⟩
    rcases h with u|u|⟨f,i,e⟩
    · omega
    · omega
    · exact e (v f i)

def extra (f : Free) (limit : Nat) (tag : Width) (ts : List Tile) :=
  (ts.map fun t => if enabled t f limit tag then t.len else 0).sum

theorem extended {K I m u st total Q}
    (v : Valid I) (live : Six.RealOnly I) (h : Six.Execute K I m u st total Q)
    (Bloop Hc : Nat) :
    st.managed + (st.scratch+Bloop+Hc) ≤ I.length + 2*total + Q + Bloop + Hc ∧
    st.managed ≤ I.length + total := by
  obtain ⟨_,_,_,e,b,_⟩ := Six.stages v live h
  omega
end Cycle.Seven.Tile
