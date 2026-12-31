import Groups
namespace Cycle.Seven
open Six

variable {g : Graph} {K : Nat} {cs : List Call} {gs : List Group}
  {I : ES} {S D : Pieces} {js : List Job} {ss : Slices} {lists : List (List Job)}

-- Emitted groups are run first and release their scratch.
def terminal (g : Graph) (gs : List Group) (js : List Job) (m : RAM) :=
  let r := groupsRun g gs m
  snapRun g js (snapSave js r) r

def intermediate (g : Graph) (gs : List Group) (lists : List (List Job)) (m : RAM) :=
  runSlices g lists (groupsRun g gs m)

theorem terminal_ok (v : Valid I) (h : Invariant I S cs) (b : Groups g K cs gs)
    (j : Matches (firstJob g) S js) (m : RAM) :
    Effect I m (terminal g gs js m) := by
  have nd := (h.partition.map Edge.dst).nodup_iff.mpr (v.perm.nodup_iff.mp v.once)
  have n : (dsts (paths S) ++ dsts (cover cs)).Nodup := by simpa [dsts] using nd
  obtain ⟨x,y,_⟩ := disjoint_parts n
  rw [terminal,snapshot_link j]
  exact (reverse_order (groups_ok b h.cycles y m) (snap_effect h.active x _) nd
    (balance_paths v h)).permute h.partition

theorem intermediate_ok (v : Valid I) (h : Invariant I ss.flatten cs)
    (b : Groups g K cs gs) (j : Matches (Matches (lastJob g)) ss lists) (m : RAM) :
    (intermediate g gs lists m).data = (stage ss.flatten cs m).data := by
  obtain ⟨f,p⟩ := stage_ok v h m
  have nd := p.nodup_iff.mpr v.once
  have n : (dsts (rings ss.flatten) ++ dsts (cover cs)).Nodup := by
    simpa [stageEdges,dsts] using nd
  obtain ⟨x,y,_⟩ := disjoint_parts n
  rw [intermediate,slices_link j,sliced_eq h.active x]
  exact same_data (reverse_order (groups_ok b h.cycles y m)
    (rotate_effect h.active x _) nd (ring_perm h.active).2) f

-- A stage may use its own DAG. Lists of jobs are semantic instances
-- of parameterized bodies, not stored code for every lane.
inductive Program : Type where
  | final (g : Graph) (groups : List Group) (active : List Job)
  | reuse (g : Graph) (groups : List Group) (active : List (List Job)) (rest : Program)

def execute : Program → RAM → RAM
  | .final g gs active,m => terminal g gs active m
  | .reuse g gs active rest,m => execute rest (intermediate g gs active m)

inductive Compiled (K : Nat) : ES → Program → Prop where
  | final {g gs S D cs I js} : Trace I S D cs → S.length ≤ K →
    Groups g K cs gs → Matches (firstJob g) S js →
    Compiled K I (.final g gs js)
  | reuse {g gs S D cs I ss lists rest} :
    RealOnly I → Trace I S D cs → S.Perm (List.flatten ss) →
    (∀ s ∈ ss, s.length ≤ K) → Groups g K cs gs →
    Matches (Matches (lastJob g)) ss lists →
    Compiled K (residual ss.flatten) rest →
    Compiled K I (.reuse g gs lists rest)

theorem equivalent {pr} (v : Valid I) (c : Compiled K I pr) (m : RAM) :
    Effect I m (execute pr m) := by
  induction c generalizing m with
  | final t _ b j => exact terminal_ok v (lemma1_rows v t).1 b j m
  | @reuse g gs S D cs I ss lists rest live t p _ b j _ ih =>
    have h := reorder (lemma1_rows v t).1 p
    have rv := residual_valid h.balance (unique_starts v h)
    have r := ih rv (intermediate g gs lists m)
    have e := intermediate_ok v h b j m
    apply stage_correct v live h
    constructor
    · intro a i
      rw [execute,r.hit a i]
      simp only [value,e]
    · intro x hx
      rw [execute,r.miss x hx,e]

theorem same_as_six {pr m u st total Q} (v : Valid I) (live : RealOnly I)
    (c : Compiled K I pr) (s : Six.Execute K I m u st total Q) :
    (execute pr m).data = u.data :=
  same_data (equivalent v c m) (stages v live s).1

theorem same_as_snapshot {pr} (v : Valid I) (c : Compiled K I pr)
    (h : Trace I S D cs) (m) :
    (execute pr m).data = (snapshot S cs m).data :=
  same_data (equivalent v c m) (snapshot_core v (lemma1_rows v h).1 m).1
end Cycle.Seven
