import Edges
namespace Cycle
def value (m : RAM) (e : Edge) := if e.live then m.data e.src else m.data e.dst
structure Effect (es : ES) (m r : RAM) : Prop where
  hit : ∀ e ∈ es, r.data e.dst = value m e
  miss : ∀ x ∉ dsts es, r.data x = m.data x

def store (m : RAM) (e : Edge) (v : Nat) : RAM :=
  if e.live then put m e.dst v else m
def back : ES → RAM → RAM
  | [], m => m
  | e :: es, m =>
    let r := back es m
    store r e (r.data e.src)

theorem back_append (a b : ES) (m) : back (a++b) m = back a (back b m) := by
  induction a with
  | nil => rfl
  | cons e a ih => simp only [List.cons_append, back, ih]

theorem back_tmp (a : ES) (m) : (back a m).tmp = m.tmp := by
  induction a with
  | nil => rfl
  | cons e es ih => cases h : e.live <;> simp [back,store,put,h,ih]

variable {es : ES} {e : Edge} {m r : RAM}
theorem store_effect (a : Effect es m r) (d : e.dst ∉ dsts es) :
    Effect (e::es) m (store r e (m.data e.src)) := by
  have same (x) (hx : x ≠ e.dst) :
      (store r e (m.data e.src)).data x = r.data x := by
    cases h : e.live <;> simp [store,h,put,hx]
  constructor
  · intro f hf
    rcases List.mem_cons.mp hf with rfl|hf
    · cases h : f.live <;> simp [store,h,value,put,a.miss f.dst d]
    · have ne : f.dst ≠ e.dst :=
        fun eq => d (eq ▸ (show f.dst ∈ dsts es from List.mem_map_of_mem hf))
      rw [same f.dst ne]; exact a.hit f hf
  · intro x hx
    simp only [dsts,List.map_cons,List.mem_cons,not_or] at hx
    rw [same x hx.1,a.miss x hx.2]

theorem back_effect {s t} (w : Walk s es t) (nd : (dsts es).Nodup)
    (fresh : s ∉ dsts es) (m : RAM) : Effect es m (back es m) := by
  induction es generalizing s with
  | nil => exact ⟨by simp,fun _ _ => rfl⟩
  | cons e es ih =>
    obtain ⟨rfl,tail⟩ := w
    obtain ⟨ne,nd'⟩ := List.nodup_cons.mp nd
    have a := ih tail nd' ne
    have f : e.src ∉ dsts es := fun h => fresh (List.mem_cons_of_mem _ h)
    simp only [back, a.miss _ f]
    exact store_effect a ne

-- Cut followed by the remainder in forward order. Reverse the remainder
-- first. Its initial vertex is the destination of the cut.
def closeAt (e : Edge) (rest : ES) (m : RAM) : RAM :=
  let start := if e.live then {m with tmp := m.data e.src} else m
  let r := back rest start
  store r e r.tmp

theorem close_effect (cl : closed (e::es)) (nd : (dsts (e::es)).Nodup) (m : RAM) :
    Effect (e::es) m (closeAt e es m) := by
  obtain ⟨s,w⟩ := cl
  obtain ⟨rfl,w⟩ := w
  obtain ⟨ne,ns⟩ := List.nodup_cons.mp nd
  cases h : e.live with
  | false =>
    have a := store_effect (e:=e) (back_effect w ns ne m) ne
    simpa [closeAt,h,store] using a
  | true =>
    let m' := {m with tmp := m.data e.src}
    have a : Effect es m (back es m') := by
      have t := back_effect w ns ne m'
      exact ⟨t.hit,t.miss⟩
    simp only [closeAt,h,if_true,back_tmp]
    exact store_effect a ne

theorem Effect.permute {fs : ES} (a : Effect es m r) (p : es.Perm fs) :
    Effect fs m r :=
  ⟨fun f hf => a.hit f (p.mem_iff.mpr hf),
   fun x hx => a.miss x (fun j => hx ((p.map Edge.dst).mem_iff.mp j))⟩

-- Disjoint cycles can execute sequentially. No source of the suffix
-- has been touched by the prefix.
theorem then_effect {a b : ES} {u : RAM}
    (ha : Effect a m r) (hb : Effect b r u)
    (nd : (dsts (a++b)).Nodup) (bal : (dsts b).Perm (srcs b)) :
    Effect (a++b) m u := by
  have app : dsts (a++b) = dsts a ++ dsts b := List.map_append
  rw [app] at nd
  have dis := (disjoint_parts nd).2.2
  have old (x) (hx : x ∈ dsts b) : r.data x = m.data x :=
    ha.miss x (fun i => dis x i hx)
  constructor
  · intro f hf
    rcases List.mem_append.mp hf with i|i
    · rw [hb.miss _ (dis _ (List.mem_map_of_mem i)),ha.hit f i]
    · rw [hb.hit f i]
      unfold value
      rw [old _ (bal.mem_iff.mpr (List.mem_map_of_mem i)),old _ (List.mem_map_of_mem i)]
  · intro x hx
    simp only [app,List.mem_append,not_or] at hx
    rw [hb.miss x hx.2,ha.miss x hx.1]
end Cycle
