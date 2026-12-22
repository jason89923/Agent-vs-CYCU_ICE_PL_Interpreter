import OurScheme.Value

/-!
# Pretty printer

Source: OurSchemeProj1.md p.19-21 ("Rules for printing an S-expression s"):

```
if s is an atom
  then print s with no leading white space and with one trailing '\n'
       note : For 'nil', '()' and '#f', always print 'nil'.
       note : For '#t' and 't', always print '#t'.
else { // s is of the form : '(' s1 s2 ... sn [ '.' snn ] ')'
  let M be the number of characters that are already printed on the current line
  print '(', print one space, print s1
  print M+2 spaces, print s2
  ...
  print M+2 spaces, print sn
  if there are '.' and snn following sn
    print M+2 spaces, print '.', print '\n'
    print M+2 spaces, print snn
  print M spaces, print ')', print '\n'
}
```

"M" is the indentation of the enclosing list (the examples on p.20-21 and all judge answers
show that text printed before the S-expression – the prompt `> `, or output of `write` /
`display-string` – does not count).  `indent` below is that M.

Atoms (Proj1 p.2, p.4; Proj2 p.28; Proj3 p.6, p.8):
* INT in decimal, FLOAT with three decimals (`Num.formatFloat`),
* STRING with its enclosing double quotes and its (escape-processed) content verbatim,
* `nil`, `#t`, symbols by name,
* functions as `#<procedure NAME>` where NAME is the primitive's name, the `define`d name of
  a user function, or `lambda` for a nameless function,
* ERROR objects like strings (Proj4 p.18 "若在 prompt level evaluate 一個 S-expression 而得一
  error-object、此 error-object 是以'write'的方式印出來").
-/

namespace OurScheme

def spaces (n : Nat) : String := "".pushn ' ' n

def atomText : Value → String
  | .int n => toString n
  | .float f => Num.formatFloat f
  | .str _ s => "\"" ++ s ++ "\""
  | .errObj _ s => "\"" ++ s ++ "\""
  | .sym s => s
  | .nil => "nil"
  | .t => "#t"
  | .prim name => "#<procedure " ++ name ++ ">"
  | .lambda _ name _ _ => "#<procedure " ++ name ++ ">"
  | .cons .. => ""  -- not an atom

mutual
/-- Pretty print `v` (ends with a line-enter); `indent` = M of the enclosing list. -/
def pp (indent : Nat) : Value → String
  | .cons _ a d => "( " ++ pp (indent + 2) a ++ ppRest (indent + 2) d ++ spaces indent ++ ")\n"
  | v => atomText v ++ "\n"

/-- Elements s2 ... sn [. snn] of a list printed at indentation `ind` (= M+2). -/
def ppRest (ind : Nat) : Value → String
  | .nil => ""
  | .cons _ a d => spaces ind ++ pp ind a ++ ppRest ind d
  | v => spaces ind ++ ".\n" ++ spaces ind ++ pp ind v
end

/-- Top-level pretty print. -/
def prettyPrint (v : Value) : String := pp 0 v

/-- Output of `write` (Proj4 p.4: "prints the given argument in a way that is just like how
PrintSExpression() works"); the examples on p.4-5 show that no final line-enter is printed. -/
def writeText (v : Value) : String :=
  let s := prettyPrint v
  if s.endsWith "\n" then String.ofList s.toList.dropLast else s

end OurScheme
