import Dynamic
namespace Cycle.Seven.Flow

def managed : Space → Bool
  | .managed => true
  | _ => false

def touches (s d) := managed s || managed d
def ext : Space → Bool
  | .scratch _ => true
  | _ => false
def priv : Space → Bool
  | .privateWord => true
  | _ => false

structure Metric where
  select : Space → Space → Bool
  bytes : Bool

def C : Metric := ⟨touches,false⟩
def CD : Metric := ⟨fun _ d => managed d,false⟩
def CT : Metric := ⟨fun s d => managed s && ext d,false⟩
def CP : Metric := ⟨fun s d => managed s && priv d,false⟩
def RD : Metric := ⟨fun s _ => managed s,true⟩
def WD : Metric := ⟨fun _ d => managed d,true⟩
def WT : Metric := ⟨fun _ d => ext d,true⟩

def metric (m : Metric) (r : Node) (p : Pack) :=
  match r with
  | .move s d b => if m.select s d then
      if m.bytes then (setWidth b p).bytes else p.calls
    else 0
  | _ => 0

def charge (m : Metric) (g : Graph7) : Score := fun i w =>
  match g i with
  | .move s d b => if m.select s d then (if m.bytes then b.getD w else 1) else 0
  | _ => 0

def sumRows (f : Nat → Nat) : Nat → Nat
  | 0 => 0
  | n+1 => sumRows f n + f n

def measure (m : Metric) (g : Graph7) (f : ArrayOf Pack) :=
  sumRows (fun i => metric m (g i) (f i))

theorem metric_eq (m g i xs) :
    metric m (g i) (pack xs) = total (charge m g i) xs := by
  have a (b) : (setWidth b (pack xs)).bytes = total (fun w => b.getD w) xs := by
    rw [← rebound,(fields _).2.1]
    induction xs <;> simp_all [total,bind]
  have j : total (fun _ => 1) xs = xs.length := by
    clear a; induction xs <;> simp_all [total,Nat.add_comm]
  have k : total (fun _ => 0) xs = 0 := by clear a j; induction xs <;> simp_all [total]
  unfold charge metric
  cases g i <;> simp only [k]
  split <;> simp_all only [if_true,if_false,Bool.false_eq_true,ite_true,ite_false,k]
  all_goals cases m.bytes <;> simp_all [fields]

variable {g : Graph7} {n : Nat} {roots : List (Nat × Nat)}
theorem measure_eq (o : Ordered g n) (v : ∀ p ∈ roots, p.1 < n) (m : Metric) :
    measure m g (compileFlow g n roots) n = rootTotal (eval g (charge m g)) roots := by
  rw [← exact_count _ _ _ o v,propagate]
  generalize history g n roots = d
  clear o v
  unfold measure
  induction n <;> simp_all [sumRows,pending,metric_eq]

theorem classes (g f n) :
    measure C g f n = measure CD g f n + measure CT g f n + measure CP g f n := by
  unfold measure
  induction n with
  | zero => rfl
  | succ n ih =>
    have t : metric C (g n) (f n) = metric CD (g n) (f n) +
        metric CT (g n) (f n) + metric CP (g n) (f n) := by
      cases g n with
      | move s d b => cases s <;> cases d <;> simp [metric,C,CD,CT,CP,touches,managed,ext,priv]
      | _ => rfl
    simp only [sumRows]; omega

def baseEnd : Space → Nat → Nat
  | .scratch o,w => o+w
  | _,_ => 0
def finish (r : Node) (w : Nat) :=
  match r with
  | .move s d b => max (baseEnd s (b.getD w)) (baseEnd d (b.getD w))
  | _ => 0

def endAt (r : Node) (p : Pack) := if p.calls = 0 then 0 else finish r p.high
def maxRows (g : Graph7) (f : ArrayOf Pack) : Nat → Nat
  | 0 => 0
  | n+1 => max (maxRows g f n) (endAt (g n) (f n))

theorem end_max (r xs k) : endAt r (pack xs) ≤ k ↔ ∀ w ∈ xs, finish r w ≤ k := by
  have mono (a b : Nat) (h : a ≤ b) : finish r a ≤ finish r b := by
    cases r with
    | move s d w => cases s <;> cases d <;> cases w <;> simp [finish,baseEnd] <;> omega
    | _ => exact Nat.le_refl _
  cases xs with
  | nil => simp [endAt,pack,empty]
  | cons x xs =>
    have hx : (pack (x::xs)).high ∈ x::xs := by
      induction xs generalizing x with
      | nil => simp [pack,plus,single,empty]
      | cons a l ih =>
        specialize ih a
        change max x (pack (a::l)).high ∈ _
        rcases Nat.le_total x (pack (a::l)).high with h|h
        · rw [Nat.max_eq_right h]; exact List.mem_cons_of_mem _ ih
        · rw [Nat.max_eq_left h]; simp
    rw [endAt,if_neg (by rw [(fields _).1]; simp)]
    exact ⟨fun u w i => Nat.le_trans (mono _ _ (((fields _).2.2 _).mp (Nat.le_refl _) w i)) u,
      fun f => f _ hx⟩

def excess (g : Graph7) (K : Nat) : Score :=
  fun i w => if finish (g i) w ≤ K then 0 else 1

theorem peak_exact (o : Ordered g n) (v : ∀ p ∈ roots, p.1 < n) (K) :
    maxRows g (compileFlow g n roots) n ≤ K ↔ rootTotal (eval g (excess g K)) roots = 0 := by
  rw [← exact_count _ _ _ o v,propagate]
  generalize history g n roots = d
  clear o v
  induction n with
  | zero => simp [maxRows,pending]
  | succ n ih =>
    have t (l) : total (excess g K n) l = 0 ↔ ∀ w ∈ l, finish (g n) w ≤ K := by
      induction l with
      | nil => simp [total]
      | cons a l j =>
        rw [total,Nat.add_eq_zero_iff,j,List.forall_mem_cons]
        simp [excess]
    rw [maxRows,Nat.max_le,ih,pending,Nat.add_eq_zero_iff,t,Function.comp_apply,end_max]
end Cycle.Seven.Flow
