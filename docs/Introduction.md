# Welcome to Loi
Loi is a programming language unlike any other. It follows a strict paradigm, but rather than being pure FP or OOP, Loi follows a unique paradigm known as autoconstructor programming (ACP). Instead of building blocks being functions or objects, the smallest composable piece is an *autoconstructor*.[^1]

## Basic Syntax
Loi syntax is somewhere between Python and a shell script. Some example code is below:

```py
println("Hello, world!")

# Fizzbuzz up to 30
for i : 1..30 #[ inclusive range ]#
    if i % 15 == 0
        println("FizzBuzz")
    else if i % 3 == 0
        println("Fizz")
    else if i % 5 == 0
        println("Buzz")
    else
        println(i)
```

The basic control flow keywords are `if`, `else,` `for`, and `while`. Also, `continue` and `break` can also be used inside of loops.

## Primitives
|       Type       |   Name    |           Examples           | Default |
|:----------------:|:---------:|:----------------------------:|:-------:|
|     Boolean      |  `bool`   |       `true`, `false`        | `false` |
|      String      | `string`  |           `"text"`           |  `""`   |
|      Double      |   `num`   |       `2`, `.3`, `4.`        |   `0`   |
|  Signed integer  | `int<n>`  |   `int32(10)`, `int9(-2)`    |   `0`   |
| Unsigned integer | `uint<n>` | `uint16(4)`, `uint123(3274)` |   `0`   |

Loi supports signed and unsigned integers of any integer size. Booleans are equivalent to `uint1` except for stringifying differently, and will be treated identically to `uint1` in most circumstances. Calling a builtin type functions as a cast (most useful between number types). Numbers are literal and arbitrary-precision until reaching an operation, where they are converted to `num` if nothing else attempts to convert them.[^2]

## Autoconstructor Basics
An autoconstructor is what the name suggests: something that constructs itself, i.e. a function that returns itself. One can think of an autoconstructor as a pair of a function and a struct. It has an executable body and stores the current value of each parameter. These default values can be accessed with the `.` operator. An autoconstructor definition has three parts:
- The signature — written like `name param1, param2 = value2, param3`
- The header — an optional section, written as the pipe symbol (`|`) followed by a single line of code; variables declared in the header are public
- The body — either a linebreak and an indented set of lines, or a semicolon (`;`) for an empty body

For example, one might write an autoconstructor that doubles and prints the input:

```py
double x = 0 | x2 = x * 2
    println(x2)

println(double.x)          # 0
a = double(5)              # 10
println(a.x + ", " + a.x2) # 5, 10
println(double.x)          # still 0
```

Passing values back to a caller can be done through public local variables, as seen above with `x2`, though this can be cumbersome. Instead, Loi offers a `return` keyword to imitate other languages. While this behaves almost exactly like a regular function would, it works by adding an invisible public variable to the autoconstructor, and fetching that at the callsite.[^3]

```py
double x
    return x * 2
println(double(5)) # 10
```

## More on Autoconstructors
Autoconstructors can also be used as records to store data, similar to how an object in OOP might. Calling one with `{}` instead of `()` will avoid running the body, if one is present.

```py
struct x, y;
a = struct{1, 5}
println(a.y) # 5

function x
    x = 10
a = function{3}
println(a.x) # 3
a = a()
println(a.x) # 10
```

Definitions can be nested:
```py
outer
    inner x = 6;
println(outer.inner.x) # 6
```

Private objects are declared by parenthesizing the object name in its definition:
```py
a
    b;
    (c);
    d = c # fine
a.b # fine
a.c # ERROR
```

To merge files, the `include` keyword essentially pastes the syntax tree from the specified file or library into the current scope.[^4] An include ending in `.loi` will be fetched as a file from the current directory, and an include without an extension will be fetched from the standard library. To simulate namespaces, you can include into an object definition:
```py
# foo.loi
object | value = 3;
(private_object) | value = 9;
variable = 4
```
```py
# main.loi
namespace | include foo.loi;
println(namespace.object.value)         # 9
println(namespace.variable)             # 4
println(namespace.private_object.value) # ERROR
```

Everything in Loi is an autoconstructor, even builtins like numbers. Since an autoconstructor is necessarily callable, this makes everything callable an unlimited number of times (since nothing can return anything that *isn't* an autoconstructor). Thus, `3()()()()()` is perfectly valid Loi.

## Autoconstructor Types
In Loi, types are completely implicit, and functions are generic by default. Despite this, Loi is strictly and statically typed. Any assigned variable must retain the same type throughout its entire lifetime, and types must be compile-time constants. The type of any autoconstructor is determined by the parent and the type of all children. For example, in the following code:

```py
generic x;
a = generic(4)
b = generic("string")
c = generic(3.9)
```
The type of `a` and the type of `c` are the same, because they have the same parent (`generic`) and the type of their children (`x`) are the same (`num`), but the type of `b` is different, since despite having the same parent, the child has a different type (`string`). To create a typed instance without running the constructor, you can use braces: `generic{num}`. Objects are equal if and only if they are of the same type and all properties are equal. The builtin `type` function recursively sets all properties to default values, so in the previous example `type(a) == generic{num}` evaluates to `true`.

## Why Autoconstructors?
Autoconstructors unify nearly every programming construct. Since everything is freeform and generic, the line between a DSL and a framework blur, and both are very easy to create. The language is syntactically simple, readable, and composable, even if the semantics can take some adjustment. And above all, it's unique and interesting, and no such idea can go unexplored.

[^1]: Later on, autoconstructors will often be referred to as functions where they behave like a function and objects where they behave like an object.

[^2]: Using an operator with a typed number coerces to the type of that number, unless the literal number contains a decimal and the typed number is an integer, in which case they both coerce to `num`. Assigning to a variable coerces to that variable's type, unless it has not yet received a type, in which case it coerces to `num`, even if that variable receives a typed number value later. Passing to a function that expects a certain numeric type coerces to that type.

[^3]: This distinction seems useless at first, but it's useful for some of the more advanced operations, and preserves the "purity" of ACP.

[^4]: An object or variable is exposed from the include if it would be visible if it were in an object header; specifically, public objects and variables are exposed, but private objects are not.
