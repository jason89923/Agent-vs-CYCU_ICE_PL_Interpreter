/-! Small, version-robust string helpers (the spec manipulates strings mostly as `List Char`). -/
namespace OurC.Str

def ofList (l : List Char) : String := l.foldl String.push ""

def replicate (n : Nat) (c : Char) : String := ofList (List.replicate n c)

def take (s : String) (n : Nat) : String := ofList (s.toList.take n)

def drop (s : String) (n : Nat) : String := ofList (s.toList.drop n)

def joinSep (sep : String) : List String → String
  | [] => ""
  | [x] => x
  | x :: xs => x ++ sep ++ joinSep sep xs

/-- Concatenate token lists separated by a `","` token. -/
def joinSepL : List (List String) → List String
  | [] => []
  | [x] => x
  | x :: xs => x ++ [","] ++ joinSepL xs

/-- Lexicographic comparison by character code (Java `String.compareTo` order for the ASCII
    identifiers of OurC). -/
def ltCode (a b : String) : Bool :=
  let rec go : List Char → List Char → Bool
    | [], [] => false
    | [], _ :: _ => true
    | _ :: _, [] => false
    | x :: xs, y :: ys => if x.toNat < y.toNat then true else if x.toNat > y.toNat then false else go xs ys
  go a.toList b.toList

/-- Insertion sort (specification-level clarity, inputs are small). -/
def sortStrings (l : List String) : List String :=
  let rec ins (x : String) : List String → List String
    | [] => [x]
    | y :: ys => if ltCode x y then x :: y :: ys else y :: ins x ys
  l.foldl (fun acc x => ins x acc) []

end OurC.Str
