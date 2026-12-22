/-!
# Numbers

OurScheme has two kinds of numbers (OurSchemeProj1.md p.1-2, "INT" and "FLOAT").

* **INT** – the documents only give examples (`123`, `+123`, `-123`).  The range is
  not specified by the documents; the reference implementation (teacher jar, observed as a
  black box) uses 32-bit two's-complement integers: arithmetic wraps around and an integer
  literal that does not fit into 32 bits is read as a FLOAT.  The specification follows that.
* **FLOAT** – IEEE-754 binary64 ("double").  A FLOAT literal denotes the double nearest to its
  decimal value (ties-to-even), as `Double.parseDouble` / `strtod` would produce.

Printing (OurSchemeProj1.md p.2, "When the system prints a float, it always print the fraction
part in three digits ... Use printf("%.3f", ...) in C or String.format("%.3f", ...) in Java").
The two library functions disagree only when the digits after the third decimal are (almost)
exactly one half (e.g. `1.0005`); the reference implementation prints an `ERROR-WARNING`
banner for such values instead of guessing (see `nearHalf` / `formatFloat`).  Java's
`String.format` rounds HALF_UP on the shortest decimal representation of the double, which is
what `javaFixed` implements with exact rational arithmetic (validated against
`String.format` on 20 000 random values by tools\ourscheme_javafmt\JavaFmt.java).

Everything in this file is total and computed with exact `Nat`/`Int` arithmetic.
-/

namespace OurScheme.Num

/-- Smallest / largest 32-bit integer. -/
def int32Min : Int := -2147483648
def int32Max : Int := 2147483647

def inInt32 (n : Int) : Bool := decide (int32Min ≤ n) && decide (n ≤ int32Max)

/-- Two's-complement wrap-around to 32 bits (Java `int` semantics). -/
def wrap32 (n : Int) : Int := (n + 2147483648) % 4294967296 - 2147483648

/-- Java `int` division: truncation toward zero, then wrap (`MIN / -1 = MIN`). -/
def div32 (a b : Int) : Int := wrap32 (Int.tdiv a b)

/-! ## Decimal → binary64 (correctly rounded) -/

/-- `(q, r, d)` with `num / (den * 2^e) = q + r/d`. -/
private def quotRemPow2 (num den : Nat) (e : Int) : Nat × Nat × Nat :=
  if e ≥ 0 then
    let d := den * 2 ^ e.toNat
    (num / d, num % d, d)
  else
    let n := num * 2 ^ (-e).toNat
    (n / den, n % den, den)

/-- Bit pattern of the binary64 nearest to the non-negative rational `num / den`
(round-half-to-even, overflow to +∞, gradual underflow). -/
def ratToBits (num den : Nat) : UInt64 :=
  if num == 0 || den == 0 then 0 else
  let est : Int := (Nat.log2 num : Int) - (Nat.log2 den : Int) - 52
  let e1 : Int := if (quotRemPow2 num den est).1 < 2 ^ 52 then est - 1 else est
  let e2 : Int := max e1 (-1074)
  let (q, r, d) := quotRemPow2 num den e2
  let q' := if 2 * r > d then q + 1 else if 2 * r == d && q % 2 == 1 then q + 1 else q
  let (q'', e3) := if q' == 2 ^ 53 then (2 ^ 52, e2 + 1) else (q', e2)
  if e3 > 971 then 0x7FF0000000000000
  else if q'' < 2 ^ 52 then UInt64.ofNat q''
  else UInt64.ofNat ((e3 + 1075).toNat * 2 ^ 52 + (q'' - 2 ^ 52))

/-- The double nearest to `±(mant / 10^fracDigits)`. -/
def decimalToFloat (neg : Bool) (mant : Nat) (fracDigits : Nat) : Float :=
  let bits := ratToBits mant (10 ^ fracDigits)
  Float.ofBits (if neg then bits ||| 0x8000000000000000 else bits)

def intToFloat (n : Int) : Float :=
  if n ≥ 0 then Float.ofNat n.toNat else -(Float.ofNat (-n).toNat)

/-! ## binary64 → decimal text -/

/-- Decomposition of a finite double: `(negative, m, e, lowerGapIsSmaller)` with
`|x| = m * 2^e`.  `none` for ±∞ and NaN. -/
def decompose (x : Float) : Option (Bool × Nat × Int × Bool) :=
  let bits := x.toBits
  let neg := (bits >>> 63) == 1
  let ex := ((bits >>> 52) &&& 0x7FF).toNat
  let fr := (bits &&& 0xFFFFFFFFFFFFF).toNat
  if ex == 0x7FF then none
  else if ex == 0 then some (neg, fr, -1074, false)
  else some (neg, fr + 2 ^ 52, (ex : Int) - 1075, fr == 0 && ex > 1)

private def ceilDiv (a b : Nat) : Nat := (a + b - 1) / b

/-- Search (downwards from decimal exponent `k`) for the shortest decimal `c * 10^k` that
lies inside the rounding interval `[lo, hi] * 2^(e-2)` of the double `v * 2^(e-2)`. -/
private def shortestSearch (v lo hi : Nat) (e : Int) (inclusive : Bool) :
    Nat → Int → Nat × Int
  | 0, k => (v, k)  -- unreachable in practice (fuel is generous)
  | fuel + 1, k =>
    let (a1, b1) : Nat × Nat :=
      if e - 2 ≥ 0 then (2 ^ (e - 2).toNat, 1) else (1, 2 ^ (2 - e).toNat)
    let (a, b) : Nat × Nat :=
      if k ≥ 0 then (a1, b1 * 10 ^ k.toNat) else (a1 * 10 ^ (-k).toNat, b1)
    let cmin := if inclusive then ceilDiv (lo * a) b else (lo * a) / b + 1
    let cmax := if inclusive then (hi * a) / b else ceilDiv (hi * a) b - 1
    if cmin ≤ cmax ∧ cmin ≥ 1 then
      -- the candidate closest to the exact value (ties to an even last digit)
      let q := (v * a) / b
      let rm := (v * a) % b
      let c0 := if 2 * rm > b then q + 1 else if 2 * rm == b && q % 2 == 1 then q + 1 else q
      let c := if c0 < cmin then cmin else if c0 > cmax then cmax else c0
      (c, k)
    else shortestSearch v lo hi e inclusive fuel (k - 1)

/-- Shortest decimal `(c, k)` (value `c * 10^k`) that rounds back to the positive double
`m * 2^e` – the digit string used by Java's `Double.toString`/`Formatter`. -/
def shortestDecimal (m : Nat) (e : Int) (lowerCloser : Bool) : Nat × Int :=
  let v := 4 * m
  let hi := 4 * m + 2
  let lo := if lowerCloser then 4 * m - 1 else 4 * m - 2
  let kStart : Int := ((Nat.log2 hi : Int) + e) * 30103 / 100000 + 2
  shortestSearch v lo hi e (m % 2 == 0) 1000 kStart

private def padLeft (s : String) (n : Nat) : String :=
  "".pushn '0' (n - s.length) ++ s

/-- `c * 10^k` rounded HALF_UP to `p` decimals, printed with exactly `p` decimals. -/
def fixedDecimal (c : Nat) (k : Int) (p : Nat) : String :=
  let q : Nat :=
    if k + p ≥ 0 then c * 10 ^ (k + p).toNat
    else
      let d := 10 ^ (-(k + p)).toNat
      if 2 * (c % d) ≥ d then c / d + 1 else c / d
  let ip := q / 10 ^ p
  let fp := q % 10 ^ p
  if p == 0 then toString ip else toString ip ++ "." ++ padLeft (toString fp) p

/-- Java `String.format("%.pf", x)`. -/
def javaFixed (x : Float) (p : Nat) : String :=
  match decompose x with
  | none => if x.isNaN then "NaN" else if x > 0 then "Infinity" else "-Infinity"
  | some (neg, m, e, lc) =>
    let body := if m == 0 then fixedDecimal 0 0 p else
      let (c, k) := shortestDecimal m e lc
      fixedDecimal c k p
    (if neg then "-" else "") ++ body

/-- The reference implementation's test for "the digits after the third decimal are (almost)
exactly one half", i.e. values for which C's `printf` (binary rounding) and Java's
`String.format` (HALF_UP on the shortest decimal) may print different third decimals.
Determined experimentally (black box, >1400 samples): `|frac(1000·x) − 0.5| < 0.002`,
computed in binary64. -/
def nearHalf (x : Float) : Bool :=
  let t := x * 1000
  let fr := t - t.floor
  (fr - 0.5).abs < 0.002

/-- Printed form of a FLOAT (OurSchemeProj1.md p.2 "%.3f").
For values where `nearHalf` holds, the C and Java conventions may disagree on the third
decimal; the reference implementation then prints a warning banner containing the value with
six decimals instead of the number.  (The banner is not described in the documents, which
allow either library function; it signals test data that the course avoids.) -/
def formatFloat (x : Float) : String :=
  if nearHalf x then
    "[[[[[============== ERROR-WARNING --------------- >>>>>>>" ++ javaFixed x 6 ++
      "<<<<<< --------------- ERROR-WARNING ==============]]]]]"
  else javaFixed x 3

end OurScheme.Num
