# Loi Operators
Every operator offered by Loi, what types it works on, and notes about behavior. All operators are left associative and binary (infix) unless specified. Alias is the function name for overloading (example below), which takes one argument for non-unary operators and zero arguments for unary operators.

| Operator | Purpose                           | Operand Type(s)     | Precedence | Alias             | Notes                                                            |
|:-:       |:-:                                |:-:                  |:-:         |:-:                |:-:                                                               |
| `,`      | list separator                    | any                 | 1          |                   |                                                                  |
| `:`      | pair                              | any                 | 2          |                   | only used in for-loops and named arguments                       |
| `->`     | inline lambda                     | arg list `->` any   | 3          |                   | right associative                                                |
| `=>`     | multiline lambda                  | arg list `=>` body  | 3          |                   | right associative                                                |
| `=`      | assignment                        | lvalue `=` any      | 3          |                   | returns `right`, right associative                               |
| `and`    | logical and                       | any                 | 4          |                   | casts operands to `bool`                                         |
| `or`     | logical or                        | any                 | 4          |                   | casts operands to `bool`                                         |
| `==`     | equality comparison               | any                 | 5          | `compare` (`==0`) | `false` if operand types aren't equal or numbers                 |
| `!=`     | inequality comparison             | any                 | 5          | `compare` (`!=0`) | `true` if operand types aren't equal or numbers                  |
| `<`      | less-than comparison              | numbers             | 6          | `compare` (`<0`)  |                                                                  |
| `>`      | greater-than comparison           | numbers             | 6          | `compare` (`>0`)  |                                                                  |
| `<=`     | less-than-or-equals comparison    | numbers             | 6          | `compare` (`<=0`) |                                                                  |
| `>=`     | greater-than-or-equals comparison | numbers             | 6          | `compare` (`>=0`) |                                                                  |
| `&`      | bitwise and                       | numbers             | 7          | `bitwise_and`     |                                                                  |
| `\|`     | bitwise or                        | numbers             | 7          | `bitwise_or`      |                                                                  |
| `~`      | bitwise xor                       | numbers             | 7          | `bitwise_xor`     |                                                                  |
| `..`     | range                             | numbers             | 8          | `range`           | truncates operands, inclusive on both ends                       |
| `+`      | addition                          | numbers, strings    | 9          | `add`             | concatenates strings; anything added to a string casts to string |
| `-`      | subtraction                       | numbers             | 9          | `sub`             |                                                                  |
| `*`      | multiplication                    | numbers             | 10         | `mul`             |                                                                  |
| `/`      | division                          | numbers             | 10         | `div`             |                                                                  |
| `%`      | modulo                            | integers            | 10         | `mod`             | truncated modulo                                                 |
| `<<`     | bitshift left                     | integers            | 11         | `bitshift_left`   |                                                                  |
| `>>`     | bitshift right                    | integers            | 11         | `bitshift_right`  |                                                                  |
| `^`      | exponentiation                    | numbers             | 12         | `exp`             | right associative                                                |
| `-`      | numeric negation                  | numbers             | 13         |                   | unary, equivalent to `0 - operand`                               |
| `!`      | boolean negation                  | any                 | 13         |                   | unary, casts operand to `bool`                                   |
| `~`      | bitwise negation                  | integers            | 13         | `bitwise_neg`     | unary                                                            |
| `[`      | array index                       | any `[` integer `]` | 14         | `index`           | right operand extends until `]`                                  |
| `(`      | function call                     | any                 | 14         |                   | right operand extends until `)`                                  |
| `{`      | virtual call                      | any                 | 14         |                   | right operand extends until `}`                                  |
| `?`      | get arguments                     | any                 | 15         |                   | see [Reflection.md](Reflection.md)                               |
| `.*`     | get properties                    | any                 | 15         |                   | see [Reflection.md](Reflection.md)                               |
| `.`      | member access                     | any `.` any         | 15         |                   | see [Reflection.md](Reflection.md)                               |

Binary operators that return the same type as the left operand can be paired with `=`. If `?` is an operator satisfying this, then `a ?= b` is equivalent to `a = a ? b`.

Any operator with an integer operand will truncate a `num` into `int64`.

Example of overloading the `+` operator for a custom type:
```py
custom x = num
    add other
        x += other.x
a = custom(5)
b = custom(10)
c = a + b
println(a + ", " + b + ", "  + c) # 5, 10, 15
```
