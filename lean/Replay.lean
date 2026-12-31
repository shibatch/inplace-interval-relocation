import Cycle
namespace Cycle

-- A functional representation of the RAM, with one private temporary.
-- In the mathematical model each lookup and store is a unit operation.
structure RAM where
  data : Int → Nat
  tmp : Nat

def put (m : RAM) (addr : Int) (v : Nat) : RAM :=
  {m with data := fun i => if i = addr then v else m.data i}

structure Result where
  mem : RAM
  ticks : Nat
  high : Nat
  count : Nat

abbrev Action := Int → RAM → Result

-- Sequential composition passes the updated state to the next call.
def followed (r : Result) (k : RAM → Result) : Result :=
  let s := k r.mem
  ⟨s.mem, r.ticks + s.ticks, max r.high s.high, r.count + s.count⟩

def wrap (r : Result) : Result :=
  {r with high := 1 + r.high, ticks := 1 + r.ticks}

-- Iterate without retaining prior iterations. Each step computes the next
-- base by signed addition. Only the loop as a whole requires a frame.
def iterate (act : Action) (t : Int) : Nat → Action
  | 0 => fun _ m => ⟨m,0,0,0⟩
  | n+1 => fun x m =>
    let r := act x m
    followed {r with ticks := 1+r.ticks} (iterate act t n (x+t))

def run : Code → Action
  | .skip => fun _ m => ⟨m,1,1,0⟩
  | .move s d => fun x m => ⟨put m (x+d) (m.data (x+s)),5,1,1⟩
  | .save s => fun x m => ⟨{m with tmp := m.data (x+s)},4,1,0⟩
  | .restore d => fun x m => ⟨put m (x+d) m.tmp,4,1,1⟩
  | .seq a b => fun x m => wrap (followed (run a x m) (run b x))
  | .loop n o t a => fun x m => wrap (iterate (run a) t n (x+o) m)

def Costs (act : Action) (time space wc : Nat) :=
  ∀ x m, (act x m).ticks = time ∧ (act x m).high ≤ space ∧ (act x m).count = wc

theorem iterate_cost {act time space wc} (h : Costs act time space wc)
    (t : Int) (n : Nat) : Costs (iterate act t n) (n*(1+time)) space (n*wc) := by
  induction n with
  | zero => intro x m; simp [iterate]
  | succ n ih =>
    intro x m
    obtain ⟨a,b,c⟩ := h x m
    obtain ⟨d,e,f⟩ := ih (x+t) (act x m).mem
    simp only [iterate, followed, Nat.succ_mul]
    omega

theorem run_cost (b : Code) : Costs (run b) (work b) (peak b) (writes b) := by
  induction b with
  | seq a b ha hb =>
    intro x m
    have u := ha x m
    have v := hb x (run a x m).mem
    simp only [run, wrap, followed, work, peak, writes]
    omega
  | loop n o t a ha =>
    intro x m
    have u := iterate_cost ha t n (x+o) m
    simp only [run, wrap, work, peak, writes]
    omega
  | _ => intro x m; simp [run, work, peak, writes]

variable {g : Graph}
def execute : Bands g → RAM → Result
  | [], m => ⟨m,1,0,0⟩
  | x::xs, m => followed (run (group x) 0 m) (execute xs)

theorem execute_cost (ys : Bands g) (m : RAM) :
    (execute ys m).ticks = execTime ys ∧
    (execute ys m).high ≤ frames ys ∧ (execute ys m).count = stores ys := by
  induction ys generalizing m with
  | nil => simp [execute, execTime, replay, frames, stores]
  | cons x xs ih =>
    have a := run_cost (group x) 0 m
    have b := ih (run (group x) 0 m).mem
    simp only [execute, followed, execTime, replay, frames, stores] at b ⊢
    omega

theorem verified_cycle {V : Nat} {ys : Bands g} (h : History g V [] ys) (m : RAM) :
    let r := execute ys m
    r.count = V ∧
    (V = 0 → r.ticks = 1) ∧
    (0 < V → V ≤ r.ticks ∧ r.ticks + mass seek ys ≤ 67*V) ∧
    r.high ≤ 5 * depth ys := by
  have a := lemma3 h
  have b := execute_cost ys m
  have hh : frames ys ≤ 5 * depth ys := by
    cases ys with
    | nil => simp [frames, depth]
    | cons x xs =>
      have p : 0 < ht x.p := by cases x.p <;> simp [ht] <;> omega
      have q : 0 < depth (x::xs) := by simp only [depth]; omega
      omega
  dsimp only
  omega
end Cycle

#print axioms Cycle.verified_cycle
