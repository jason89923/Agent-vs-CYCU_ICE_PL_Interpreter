import OurC.Basic.Str

/-!
# Numeric foundations shared by all project levels

* `int` values are 32-bit two's complement integers (overflow wraps).  The documents never state a
  width; the reference behaviour (and the `printf`-style hint of OurC-Proj1 p.11) is that of a
  32-bit C/Java `int`.  Division and remainder truncate toward zero (C semantics).
* `float` values are IEEE-754 binary64 (`Float` in Lean, `double` in C/Java); float *constants*
  are first rounded to single precision (see `floatOfLiteral`).
* All conversions between decimal text and binary floating point are done *exactly* here
  (no reliance on library rounding): literals are rounded to nearest-even; `%1.3f` output rounds
  the shortest round-trip decimal of the value half-up (OurC-Proj1 p.11 item 5: "float 印出來時是
  取三位小數", `printf( "%1.3f", a )`, with the example `31.0625` ↦ `31.063`); see `fmtFixed3`.
-/
namespace OurC.Num

/-- Reduce an unbounded integer to the 32-bit two's complement range. -/
def wrap32 (i : Int) : Int :=
  let m := i % 4294967296
  if m ≥ 2147483648 then m - 4294967296 else m

def fitsInt32 (i : Int) : Bool := -2147483648 ≤ i && i ≤ 2147483647

/-- Integer division truncating toward zero (C99 `/`). Caller guarantees `b ≠ 0`. -/
def tdiv (a b : Int) : Int :=
  let q : Int := (a.natAbs / b.natAbs : Nat)
  if (a < 0) != (b < 0) then -q else q

/-- Remainder matching `tdiv` (C99 `%`): `a = b * tdiv a b + tmod a b`. -/
def tmod (a b : Int) : Int := a - b * tdiv a b

/-- Number of decimal digits of a natural number (`0` has 1 digit). -/
def decDigits (n : Nat) : Nat := (toString n).length

/-- Bit length of a natural number (`0` has length 0). -/
def bitLen : Nat → Nat
  | 0 => 0
  | n + 1 => Nat.log2 (n + 1) + 1

/-- Exact decomposition of a finite double: `|x| = m * 2^e`, plus the sign bit.
    `none` for infinities and NaN. -/
structure Decoded where
  neg : Bool
  mant : Nat
  exp : Int
  /-- biased exponent field (0 for subnormals) -/
  bexp : Nat

def decode (x : Float) : Option Decoded :=
  let b : Nat := x.toBits.toNat
  let neg := b / 2^63 == 1
  let bexp : Nat := (b / 2^52) % 2048
  let frac : Nat := b % 2^52
  if bexp == 2047 then none
  else if bexp == 0 then some { neg, mant := frac, exp := -1074, bexp := 0 }
  else some { neg, mant := frac + 2^52, exp := (bexp : Int) - 1075, bexp }

/-- `|x|` as an exact fraction `n / d` (d a power of two). -/
def Decoded.toFrac (d : Decoded) : Nat × Nat :=
  if d.exp ≥ 0 then (d.mant * 2 ^ d.exp.toNat, 1) else (d.mant, 2 ^ (-d.exp).toNat)

/-- Build a positive normal double from `q * 2^e` with `2^52 ≤ q < 2^53`. Overflow gives +∞. -/
def mkFloat (q : Nat) (e : Int) : Float :=
  let be := e + 1075
  if be ≥ 2047 then Float.ofBits (UInt64.ofNat (2047 * 2^52))
  else if be ≤ 0 then 0.0  -- underflow to zero (never reached by OurC literals)
  else Float.ofBits (UInt64.ofNat (be.toNat * 2^52 + (q - 2^52)))

/-- Correctly rounded (round-half-even) conversion of the non-negative rational `n / d` to a
    binary floating-point number with `prec` significant bits (53 = double, 24 = single),
    returned as a double.  Exponent range limits are those of double (OurC values never come
    near them). -/
def ratToFloatPrec (prec : Nat) (n d : Nat) : Float :=
  if n == 0 || d == 0 then 0.0 else
  -- choose e with 2^(prec-1) <= n / (d * 2^e) < 2^prec
  let e0 : Int := (bitLen n : Int) - (bitLen d : Int) - prec
  let scaled (e : Int) : Nat × Nat :=   -- numerator/denominator of n / (d*2^e)
    if e ≥ 0 then (n, d * 2 ^ e.toNat) else (n * 2 ^ (-e).toNat, d)
  let fix (e : Int) : Int :=
    let (a, b) := scaled e
    if a / b ≥ 2^prec then e + 1 else if a / b < 2^(prec-1) then e - 1 else e
  let e := fix (fix e0)
  let (a, b) := scaled e
  let q := a / b
  let r := a % b
  let q := if 2 * r > b || (2 * r == b && q % 2 == 1) then q + 1 else q
  let (q, e) := if q == 2^prec then (2^(prec-1), e + 1) else (q, e)
  -- widen to a 53-bit significand
  mkFloat (q * 2 ^ (53 - prec)) (e - (53 - prec : Nat))

/-- Correctly rounded conversion of `n / d` to double. -/
def ratToFloat (n d : Nat) : Float := ratToFloatPrec 53 n d

def intToFloat (i : Int) : Float :=
  let f := ratToFloat i.natAbs 1
  if i < 0 then -f else f

/-- Exact value of a finite double truncated toward zero (C cast `(int) x`). -/
def truncToInt (x : Float) : Option Int :=
  match decode x with
  | none => none
  | some d =>
    let (n, den) := d.toFrac
    let q : Int := (n / den : Nat)
    some (if d.neg then -q else q)

/-- Parse the decimal text of an OurC numeric literal (`35`, `35.67`, `.35`, `35.`, `0023`)
    into an exact fraction `n / 10^k`. -/
def parseDecimal (s : String) : Nat × Nat :=
  let (ip, fp) := match s.splitOn "." with
    | [a] => (a, "")
    | a :: b :: _ => (a, b)
    | [] => ("", "")
  let digits := (ip ++ fp).foldl (fun acc c => acc * 10 + (c.toNat - '0'.toNat)) 0
  (digits, 10 ^ fp.length)

/-- Value of a float constant.  The documents do not fix the precision of OurC `float`s; the
    type name is C's single-precision `float`, and the reference implementation (hence the PAL
    judge) rounds every float *constant* to single precision while computing in double
    precision (e.g. Proj1: `16777217.0;` prints `16777216.000`, `3 = 3.00010001;` is `true`).
    The spec follows that: constants are rounded to the nearest single-precision value, all
    arithmetic is double precision. -/
def floatOfLiteral (s : String) : Float :=
  let (n, d) := parseDecimal s
  ratToFloatPrec 24 n d

def natOfLiteral (s : String) : Nat :=
  s.foldl (fun acc c => if c.isDigit then acc * 10 + (c.toNat - '0'.toNat) else acc) 0

/-- Left-pad with zeros. -/
def padZeros (s : String) (w : Nat) : String :=
  Str.replicate (w - s.length) '0' ++ s

/-! ## `Double.toString` of Java

Used when a `float` value is concatenated to a `string` (teacher behaviour; the documents only say
"string is compatible with any (primitive) type with regard to '+'", OurC-Proj3 p.1).  We render
the shortest decimal that rounds back to the double (with at least two significant digits, as in
the JDK ≥ 19 specification of `Double.toString`), choosing the one closest to the exact value. -/

/-- Compare `a/b` with `c/d` (all naturals, `b, d > 0`). -/
def ratLt (a b c d : Nat) : Bool := a * d < c * b
def ratLe (a b c d : Nat) : Bool := a * d ≤ c * b

/-- Value `D * 10^k` as a fraction. -/
def decFrac (D : Nat) (k : Int) : Nat × Nat :=
  if k ≥ 0 then (D * 10 ^ k.toNat, 1) else (D, 10 ^ (-k).toNat)

/-- Absolute difference of two fractions, as a fraction. -/
def ratAbsDiff (a b c d : Nat) : Nat × Nat :=
  let x := a * d
  let y := c * b
  (if x ≥ y then x - y else y - x, b * d)

/-- The shortest decimal `D * 10^e10` (at least two significant digits before trailing zeros are
    stripped) that rounds back to the finite, non-zero double `dd`, closest to its exact value. -/
def shortestDecimal (dd : Decoded) : Nat × Int :=
    let (n, den) := dd.toFrac
    -- rounding interval [lo, hi] of the double
    let m := dd.mant
    let (loN, loD, hiN, hiD) :=
      let e := dd.exp
      let p2 (k : Int) (v : Nat) : Nat × Nat := if k ≥ 0 then (v * 2 ^ k.toNat, 1) else (v, 2 ^ (-k).toNat)
      let (hn, hd) := p2 (e - 1) (2 * m + 1)
      let (ln, ld) := if m == 2^52 && dd.bexp > 1 then p2 (e - 2) (4 * m - 1) else p2 (e - 1) (2 * m - 1)
      (ln, ld, hn, hd)
    let inclusive := m % 2 == 0
    let inside (fn fd : Nat) : Bool :=
      (if inclusive then ratLe loN loD fn fd && ratLe fn fd hiN hiD
       else ratLt loN loD fn fd && ratLt fn fd hiN hiD)
    -- decimal exponent: 10^k ≤ n/den < 10^(k+1)
    let k0 : Int := (decDigits n : Int) - (decDigits den : Int)
    let fixK (k : Int) : Int :=
      let (a, b) := decFrac 1 k
      let (c, d) := decFrac 1 (k + 1)
      if ratLt n den a b then k - 1 else if ratLe c d n den then k + 1 else k
    let k := fixK (fixK (fixK k0))
    -- try lengths 2..17
    let rec search (p : Nat) (fuel : Nat) : Nat × Int :=   -- digits D (p digits) and exponent of last digit
      match fuel with
      | 0 => (0, 0)
      | fuel + 1 =>
        let sc : Int := (p : Int) - 1 - k          -- D ≈ value * 10^sc
        let (an, ad) := if sc ≥ 0 then (n * 10 ^ sc.toNat, den) else (n, den * 10 ^ (-sc).toNat)
        let q := an / ad
        let cands := [q, q + 1] ++ (if q > 0 then [q - 1] else [])
        let ok := cands.filter (fun D => let (fn, fd) := decFrac D (-sc); inside fn fd)
        let best := ok.foldl (fun (acc : Option Nat) D =>
          match acc with
          | none => some D
          | some B =>
            let (bn, bd) := decFrac B (-sc)
            let (dn, dd') := decFrac D (-sc)
            let (e1n, e1d) := ratAbsDiff bn bd n den
            let (e2n, e2d) := ratAbsDiff dn dd' n den
            if ratLt e2n e2d e1n e1d then some D
            else if ratLe e2n e2d e1n e1d && ratLe e1n e1d e2n e2d && D % 2 == 0 then some D
            else some B) none
        match best with
        | some D => (D, -sc)
        | none => search (p + 1) fuel
    let (D, e10) := search 2 17
    -- strip trailing zeros
    let rec strip (D : Nat) (e : Int) (fuel : Nat) : Nat × Int :=
      match fuel with
      | 0 => (D, e)
      | f + 1 => if D % 10 == 0 && D > 0 then strip (D / 10) (e + 1) f else (D, e)
    strip D e10 20

def javaDoubleToString (x : Float) : String :=
  match decode x with
  | none => if x.isNaN then "NaN" else if x > 0 then "Infinity" else "-Infinity"
  | some dd =>
    if dd.mant == 0 then (if dd.neg then "-0.0" else "0.0") else
    let (D, e10) := shortestDecimal dd
    let ds := toString D
    let len := ds.length
    -- value = 0.ds × 10^(len + e10); scientific exponent = len + e10 - 1
    let sciE : Int := (len : Int) + e10 - 1
    let body :=
      if -3 ≤ sciE && sciE < 7 then
        if sciE ≥ 0 then
          let ip := Str.take ds (sciE.toNat + 1)
          let ip := ip ++ Str.replicate (sciE.toNat + 1 - ip.length) '0'
          let fp := Str.drop ds (sciE.toNat + 1)
          ip ++ "." ++ (if fp.isEmpty then "0" else fp)
        else
          "0." ++ Str.replicate ((-sciE).toNat - 1) '0' ++ ds
      else
        let fp := Str.drop ds 1
        Str.take ds 1 ++ "." ++ (if fp.isEmpty then "0" else fp) ++ "E" ++ toString sciE
    if dd.neg then "-" ++ body else body

/-- `%1.3f` (OurC-Proj1 p.11 item 5: "float 印出來時是取三位小數", e.g. `31.0625` ↦ `31.063`,
    `31.03125` ↦ `31.031`).  The decimal value of the double (its shortest round-trip decimal,
    the value a reader of the program text sees) is rounded half-up to three decimals; this is
    what the document's example requires (C's `printf` would print `31.062`) and what the
    reference implementation does (its `%.3f` works on the same decimal digits, so very large
    values print their 17 significant digits followed by zeros).  The sign is printed whenever
    the sign bit is set (`-0.0001` ↦ `-0.000`, as with `printf`). -/
def fmtFixed3 (x : Float) : String :=
  match decode x with
  | none => if x.isNaN then "NaN" else if x > 0 then "Infinity" else "-Infinity"
  | some dd =>
    let q : Nat :=
      if dd.mant == 0 then 0 else
      let (D, e10) := shortestDecimal dd
      -- value * 1000 = D * 10^(e10 + 3)
      let k := e10 + 3
      if k ≥ 0 then D * 10 ^ k.toNat
      else
        let p := 10 ^ (-k).toNat
        let q0 := D / p
        if 2 * (D % p) ≥ p then q0 + 1 else q0
    let s := toString (q / 1000) ++ "." ++ padZeros (toString (q % 1000)) 3
    if dd.neg then "-" ++ s else s

end OurC.Num
