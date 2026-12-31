import SixTests
import Stopping
namespace Cycle.Seven
-- The table stores one generic record per node. Links are indices, not
-- recursively inlined subtrees. Code below is the proof-level unfolding.
inductive Instr where
  | skip
  | move (s d : Int)
  | seq (i j : Nat)
  | loop (i n : Nat) (o t : Int)

def lower : Row → Instr
  | .leaf live s d => if live then .move s d else .skip
  | .cat i j => .seq j i
  | .rep i k o t => .loop i (k+1) (o+k*t) (-t)

def body (table : Nat → Instr) : Nat → Nat → Code
  | 0,_ => .skip
  | n+1,i =>
    match table i with
    | .skip => .skip
    | .move s d => .move s d
    | .seq j k => .seq (body table n j) (body table n k)
    | .loop j c o t => .loop c o t (body table n j)

variable {g : Graph} {i n : Nat} {p : Path}
theorem memo (a : At g i p) (fuel : i < n) :
    body (lower ∘ g) n i = full p := by
  induction a generalizing n with
  | @leaf i b s d e =>
    cases n with
    | zero => omega
    | succ => cases b <;> simp [body,lower,e,full]
  | cat e _ _ _ _ l r =>
    cases n with
    | zero => omega
    | succ n => simp only [body,Function.comp_apply,e,lower,full,l (n:=n) (by omega),r (n:=n) (by omega)]
  | rep e _ _ h =>
    cases n with
    | zero => omega
    | succ n => simp only [body,Function.comp_apply,e,lower,full,h (n:=n) (by omega)]

inductive Block where
  | skip
  | ref (i : Nat)
  | seq (a b : Block)
  | loop (n : Nat) (o t : Int) (a : Block)
deriving Repr

def size : Block → Nat
  | .skip | .ref _ => 1
  | .seq a b => 1 + size a + size b
  | .loop _ _ _ a => 1 + size a

def link (g : Graph) : Block → Code
  | .skip => .skip
  | .ref j => body (lower ∘ g) (j+1) j
  | .seq a b => .seq (link g a) (link g b)
  | .loop c o t a => .loop c o t (link g a)

structure Pair where
  pre : Block
  edge : Edge
  post : Block
  visits : Nat
deriving Repr

def leafPair (b : Bool) (s d : Int) : Pair := ⟨.skip,⟨s,d,b⟩,.skip,1⟩
def leftPair (u : Pair) (j : Nat) : Pair :=
  ⟨u.pre,u.edge,.seq (.ref j) u.post,u.visits+1⟩
def rightPair (u : Pair) (j : Nat) : Pair :=
  ⟨.seq u.pre (.ref j),u.edge,u.post,u.visits+1⟩
def offset (e : Edge) (x : Int) : Edge := ⟨x+e.src,x+e.dst,e.live⟩
def repPair (u : Pair) (j k q : Nat) (o t : Int) : Pair :=
  let y := o + q*t
  ⟨.seq (.loop 1 y 0 u.pre) (.loop q (o+q*t-t) (-t) (.ref j)),offset u.edge y,
   .seq (.loop (k-q) (o+k*t) (-t) (.ref j)) (.loop 1 y 0 u.post),u.visits+1⟩

-- A cut compiles both sides around one pivot in a single descent.
def compile (g : Graph) (cnt : Nat → Nat) : Nat → Nat → Nat → Pair
  | 0,_,_ => leafPair false 0 0
  | h+1,i,r =>
    match g i with
    | .leaf b s d => leafPair b s d
    | .cat j l =>
      if r < cnt j then leftPair (compile g cnt h j r) l
      else rightPair (compile g cnt h l (r-cnt j)) j
    | .rep j k o t => repPair (compile g cnt h j (r % cnt j)) j k (r / cnt j) o t

def Fits (g : Graph) (u : Pair) (x : Int) (r : Nat) (es : ES) :=
  ∃ a b, es = a ++ offset u.edge x :: b ∧ a.length = r ∧
    implements (link g u.pre) x a ∧ implements (link g u.post) x b

theorem ref_ok (h : At g i p) (x) :
    implements (link g (.ref i)) x (expand p x) := by
  rw [link,memo h (by omega)]
  exact full_ok _ _

theorem copies_add (f : Int → ES) (x t : Int) (a b : Nat) :
    copies f x t (a+b) = copies f x t a ++ copies f (x+a*t) t b := by
  induction b with
  | zero => simp [copies]
  | succ b ih =>
    rw [Nat.add_succ,copies,ih,copies,List.append_assoc]
    simp [Int.add_mul,Int.add_assoc]

theorem rep_ok {u : Pair} (h : At g i p) (x o t : Int) (q k r : Nat) (le : q ≤ k)
    (ok : Fits g u (x+(o+q*t)) r (expand p (x+(o+q*t)))) :
    Fits g (repPair u i k q o t) x (q*edges p+r) (expand (.rep p k o t) x) := by
  obtain ⟨a,b,e,j,pre,post⟩ := ok
  let z := x+(o+q*t)
  have fst : implements (link g (.loop q (o+q*t-t) (-t) (.ref i))) x
      (copies (expand p) (x+o) t q) := by
    intro m
    have h1 := rev_loop (ref_ok h) q (x+o) t m
    rw [show x+o+q*t-t=x+(o+q*t-t) by omega] at h1
    exact h1
  have lst : implements (link g (.loop (k-q) (o+k*t) (-t) (.ref i))) x
      (copies (expand p) (z+t) t (k-q)) := by
    intro m
    have h1 := rev_loop (ref_ok h) (k-q) (z+t) t m
    rw [Int.ofNat_sub le,Int.sub_mul,show z+t+(k*t-q*t)-t=x+(o+k*t) by unfold z; omega] at h1
    exact h1
  refine ⟨_,_,?_,?_,seq_ok (once_ok pre) fst,seq_ok lst (once_ok post)⟩
  · rw [expand,show k+1=q+(k-q+1) by omega,copies_add,copies_head,
      show x+o+q*t = x+(o+q*t) by omega,e]
    simp only [repPair,offset,List.append_assoc,List.cons_append,z,Int.add_assoc]
  · rw [List.length_append,copy_length,j]

def small (u : Pair) (h : Nat) :=
  u.visits ≤ h ∧ size u.pre + size u.post ≤ 8 * u.visits

theorem cut_correct {cnt : Nat → Nat} (ann : Annotated g cnt) (a : At g i p)
    (x : Int) (r : Nat) (ok : r < edges p) (fuel : ht p ≤ n) :
    let u := compile g cnt n i r
    Fits g u x r (expand p x) ∧ small u (ht p) := by
  induction a generalizing n x r with
  | leaf e =>
    cases n with
    | zero => simp [ht] at fuel
    | succ =>
      have z : r = 0 := by simp [edges] at ok; omega
      simp only [compile,e,z]
      exact ⟨⟨[],[],rfl,rfl,fun _ => rfl,fun _ => rfl⟩,by simp [small,leafPair,ht,size]⟩
  | @cat i j l a b e _ _ ha hb ia ib =>
    simp only [edges] at ok
    simp only [ht] at fuel
    cases n with
    | zero => omega
    | succ n =>
      simp only [compile,e,ann ha,expand]
      split
      · rename_i h
        obtain ⟨⟨s,t,q,d,f,jj⟩,bnd⟩ := ia (n:=n) x r h (by omega)
        refine ⟨⟨s,t ++ expand b x,?_,d,f,seq_ok (ref_ok hb x) jj⟩,?_⟩
        · simp [q,leftPair]
        · simp only [leftPair,small,ht,size] at *; omega
      · obtain ⟨⟨s,t,q,d,f,jj⟩,bnd⟩ := ib (n:=n) x (r-edges a) (by omega) (by omega)
        refine ⟨⟨expand a x ++ s,t,?_,?_,seq_ok f (ref_ok ha x),jj⟩,?_⟩
        · simp [q,rightPair]
        · rw [List.length_append,path_length,d]; omega
        · simp only [rightPair,small,ht,size] at *; omega
  | @rep i j a k o t e _ ha ia =>
    simp only [edges] at ok
    simp only [ht] at fuel
    cases n with
    | zero => omega
    | succ n =>
      simp only [compile,e,ann ha]
      have pos := pos_edges a
      have le := (Nat.div_lt_iff_lt_mul pos).mpr ok
      obtain ⟨f,bnd⟩ := ia (n:=n) (x+(o+(r / edges a : Nat)*t)) (r%edges a)
        (Nat.mod_lt _ pos) (by omega)
      have z := rep_ok ha x o t (r/edges a) k (r%edges a) (by omega) f
      rw [Nat.mul_comm (r/edges a),Nat.div_add_mod] at z
      exact ⟨z,by simp only [repPair,small,ht,size] at *; omega⟩
end Cycle.Seven
