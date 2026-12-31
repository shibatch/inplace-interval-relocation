import Correct
namespace Cycle

-- Refine RAM actions to individual operations with exactly two payload
-- registers. The trace is a proof device, not a materialized buffer.
inductive Op where
  | load (x : Int)
  | write (x : Int)
  | remember
  | recall

structure Machine where
  ram : RAM        -- managed array and private saved unit
  flight : Nat     -- one transfer unit in flight

def step (u : Machine) : Op → Machine
  | .load x => {u with flight := u.ram.data x}
  | .write x => {u with ram := put u.ram x u.flight}
  | .remember => {u with ram := {u.ram with tmp := u.flight}}
  | .recall => {u with flight := u.ram.tmp}

def evalOps (ops : List Op) (u : Machine) := ops.foldl step u
def targets : List Op → List Int
  | [] => []
  | .write x :: ops => x :: targets ops
  | _ :: ops => targets ops

theorem append_targets (a b) : targets (a++b) = targets a ++ targets b := by
  induction a with
  | nil => rfl
  | cons x a ih => cases x <;> simp [targets,ih]

theorem outside (ops : List Op) (u : Machine) (x : Int) (h : x ∉ targets ops) :
    (evalOps ops u).ram.data x = u.ram.data x := by
  induction ops generalizing u with
  | nil => rfl
  | cons op ops ih =>
    have z : x ∉ targets ops := by cases op <;> simp [targets] at h <;> simp [h]
    change (evalOps ops (step u op)).ram.data x = _
    rw [ih _ z]
    cases op <;> simp [targets] at h <;> simp [step,put,h]

def batchOps (f : Int → List Op) (t : Int) : Nat → Int → List Op
  | 0, _ => []
  | n+1, x => f x ++ batchOps f t n (x+t)

def ops : Code → Int → List Op
  | .skip, _ => []
  | .move s d, x => [.load (x+s),.write (x+d)]
  | .save s, x => [.load (x+s),.remember]
  | .restore d, x => [.recall,.write (x+d)]
  | .seq a b, x => ops a x ++ ops b x
  | .loop n o t a, x => batchOps (ops a) t n (x+o)

def Refines (f : Int → List Op) (act : Action) :=
  ∀ x u, (evalOps (f x) u).ram = (act x u.ram).mem ∧
    (targets (f x)).length = (act x u.ram).count

theorem eval_append (a b u) : evalOps (a++b) u = evalOps b (evalOps a u) :=
  List.foldl_append

theorem loop_refines {f act} (h : Refines f act) (n t) :
    Refines (batchOps f t n) (iterate act t n) := by
  induction n with
  | zero => intro x u; exact ⟨rfl,rfl⟩
  | succ n ih =>
    intro x u
    obtain ⟨e,j⟩ := h x u
    have q := ih (x+t) (evalOps (f x) u)
    rw [e] at q
    simp only [batchOps, eval_append, append_targets, List.length_append, iterate, followed,
      q.1,q.2,j,and_self]

theorem op_refines (b) : Refines (ops b) (run b) := by
  induction b with
  | seq a b ia ib =>
    intro x u
    obtain ⟨e,j⟩ := ia x u
    have q := ib x (evalOps (ops a x) u)
    rw [e] at q
    simp only [ops, eval_append, append_targets, List.length_append, run, wrap, followed,
      q.1,q.2,j,and_self]
  | loop n o t a ia => intro x u; exact loop_refines ia n t (x+o) u
  | _ => intro x u; exact ⟨rfl,rfl⟩

def stream : List Code → List Op
  | [] => []
  | b::bs => ops b 0 ++ stream bs

theorem stream_ok (bs) (u : Machine) :
    (evalOps (stream bs) u).ram = (play bs u.ram).mem ∧
    (targets (stream bs)).length = (play bs u.ram).count := by
  induction bs generalizing u with
  | nil => exact ⟨rfl,rfl⟩
  | cons b bs ih =>
    obtain ⟨e,j⟩ := op_refines b 0 u
    have q := ih (evalOps (ops b 0) u)
    rw [e] at q
    simp only [stream,eval_append,append_targets,List.length_append,play,followed,q.1,q.2,j,and_self]

-- Cardinality argument for any list of logical writes, even with duplicates.
theorem cover_bound {xs ys : List Int} (n : xs.Nodup) (s : xs ⊆ ys) :
    xs.length ≤ ys.length ∧ (xs.length = ys.length → xs.Perm ys) := by
  induction xs generalizing ys with
  | nil =>
    simp only [List.length_nil]
    exact ⟨Nat.zero_le _,fun e => by rw [List.eq_nil_of_length_eq_zero e.symm]⟩
  | cons x xs ih =>
    obtain ⟨no,nd⟩ := List.nodup_cons.mp n
    have hx : x ∈ ys := s (by simp)
    have sub : xs ⊆ ys.erase x := by
      intro z i
      have ne : z ≠ x := by intro e; subst z; contradiction
      exact (List.mem_erase_of_ne ne).mpr (s (by simp [i]))
    have a := ih nd sub
    have eq := (List.perm_cons_erase hx).length_eq
    rw [List.length_cons] at eq ⊢
    exact ⟨by omega,fun e => List.cons_perm_iff_perm_erase.mpr ⟨hx,a.2 (by omega)⟩⟩

-- Any layout-only schedule must handle a payload distinguishing a given
-- source from its destination. Its write set is independent of the payload.
variable {es : ES} {g : Graph} {ys : Bands g}
def Sufficient (es : ES) (ws : List Int) :=
  ∀ m : RAM, ∃ r, Relocates es m r ∧ ∀ x ∉ ws, r.data x = m.data x

theorem lower {ws} (v : Valid es) (s : Sufficient es ws) :
    volumeOf es ≤ ws.length ∧
    (volumeOf es = ws.length → (dsts (es.filter Edge.live)).Perm ws) := by
  have n : (dsts (es.filter Edge.live)).Nodup :=
    (v.perm.nodup_iff.mp v.once).sublist (List.filter_sublist.map Edge.dst)
  have sub : dsts (es.filter Edge.live) ⊆ ws := by
    intro x hx
    obtain ⟨e,he,rfl⟩ := List.mem_map.mp hx
    obtain ⟨i,l⟩ := List.mem_filter.mp he
    let m : RAM := ⟨fun a => if a = e.dst then 0 else 1,0⟩
    obtain ⟨r,z,h⟩ := s m
    apply Classical.byContradiction; intro bad
    have a := (z.1 e i l).symm.trans (h e.dst bad)
    simp [m,v.moved e i l] at a
  simpa [volumeOf,dsts] using cover_bound n sub

theorem theorem1 (v : Valid es) (h : Reduce es [] (calls ys)) :
    let bs := program ys
    (∀ m, Relocates es m (play bs m).mem ∧ (play bs m).count = volumeOf es) ∧
    (targets (stream bs)).Perm (dsts (es.filter Edge.live)) ∧
    (∀ u, (evalOps (stream bs) u).ram = (play bs u.ram).mem) ∧
    (∀ ws, Sufficient es ws → volumeOf es ≤ ws.length) := by
  let bs := program ys
  have sat : Sufficient es (targets (stream bs)) := by
    intro m
    refine ⟨(play bs m).mem,(correct v h m).1,?_⟩
    intro x hx
    have w := outside (stream bs) ⟨m,0⟩ x hx
    rw [(stream_ok bs _).1] at w
    exact w
  have eq := (stream_ok bs ⟨⟨fun _ => 0,0⟩,0⟩).2.trans (correct v h _).2
  exact ⟨correct v h,((lower v sat).2 eq.symm).symm,
    fun u => (stream_ok bs u).1,fun _ q => (lower v q).1⟩
end Cycle
#print axioms Cycle.theorem1
