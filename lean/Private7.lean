import Chapter7
namespace Cycle.Seven
-- Private-cycle compilation chooses the first virtual cut if present.
-- The pure flag and edge count are bottom-up annotations.
structure Info where
  count : Nat
  pureFlag : Bool

def annotate (get : Nat → Info) : Row → Info
  | .leaf live _ _ => ⟨1,live⟩
  | .cat a b => ⟨(get a).count+(get b).count,(get a).pureFlag && (get b).pureFlag⟩
  | .rep a k _ _ => ⟨(k+1)*(get a).count,(get a).pureFlag⟩

def CorrectInfo (g : Graph) (get : Nat → Info) :=
  ∀ {i p}, At g i p → get i = ⟨edges p,purePath p⟩

def info (g : Graph) (i : Nat) : Info :=
  match decode g (i+1) i with
  | some p => ⟨edges p,purePath p⟩
  | none => ⟨0,false⟩

theorem info_exists (g) : CorrectInfo g (info g) := by
  intro i p h
  simp [info,decode_ref h (i+1) (by omega)]

variable {g : Graph} {get : Nat → Info} {i n : Nat} {p : Path}
theorem prepass (ok : CorrectInfo g get) (a : At g i p) :
    annotate get (g i) = get i := by
  rw [ok a]
  cases a with
  | leaf e => rw [e]; rfl
  | cat e _ _ j k => rw [e,annotate,ok j,ok k]; rfl
  | rep e _ j => rw [e,annotate,ok j]; rfl

def cyclePair (g : Graph) (get : Nat → Info) : Nat → Nat → Pair
  | 0,_ => leafPair false 0 0
  | h+1,i =>
    match g i with
    | .leaf r s d => leafPair r s d
    | .cat j k =>
      if (get j).pureFlag && !(get k).pureFlag then rightPair (cyclePair g get h k) j
      else leftPair (cyclePair g get h j) k
    | .rep j k o t =>
      let u := cyclePair g get h j
      ⟨.loop 1 o 0 u.pre,offset u.edge o,
        .seq (.loop k (o+k*t) (-t) (.ref j)) (.loop 1 o 0 u.post),u.visits+1⟩

def unpackCut (g : Graph) (u : Pair) : Cut :=
  ⟨link g u.pre,link g u.post,u.edge.src,u.edge.dst,u.edge.live⟩

theorem private_ok (ok : CorrectInfo g get) (a : At g i p) (fuel : ht p ≤ n) :
    let u := cyclePair g get n i
    unpackCut g u = split p ∧ small u (ht p) := by
  induction a generalizing n with
  | leaf e =>
    cases n with
    | zero => simp [ht] at fuel
    | succ => simp [cyclePair,e,unpackCut,leafPair,split,link,small,size,ht]
  | cat e _ _ j k ia ib =>
    simp only [ht] at fuel
    cases n with
    | zero => omega
    | succ n =>
      simp only [cyclePair,e,ok j,ok k,split]
      split
      · obtain ⟨z,b⟩ := ib (n:=n) (by omega)
        rw [← z]
        exact ⟨by simp [unpackCut,rightPair,link,memo j (Nat.lt_succ_self _)],
          by simp only [small,rightPair,ht,size] at *; omega⟩
      · obtain ⟨z,b⟩ := ia (n:=n) (by omega)
        rw [← z]
        exact ⟨by simp [unpackCut,leftPair,link,memo k (Nat.lt_succ_self _)],
          by simp only [small,leftPair,ht,size] at *; omega⟩
  | rep e _ j ia =>
    simp only [ht] at fuel
    cases n with
    | zero => omega
    | succ n =>
      obtain ⟨z,b⟩ := ia (n:=n) (by omega)
      simp only [cyclePair,e,split,← z]
      exact ⟨by simp [unpackCut,link,offset,memo j (Nat.lt_succ_self _),Int.add_comm],
        by simp only [small,ht,size] at *; omega⟩
end Cycle.Seven
