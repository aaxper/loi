# Reflection / Metaprogramming
One of Loi's strengths is its strong metaprogramming. This builds off of generics, allowing direct operations on the composition of an autoconstructor. At its core, it's just a handful of operators:

- The `?` postfix operator, which returns a list of the names of every argument, as strings
- The `.*` postfix operator, which returns a list of the names of every member (child objects, variables, and arguments), as strings
- The `.` infix operator, which gets a property from its name; an identifier will be used literally (i.e. `f.a`), but an expression will be used a string to get a property by name (i.e. `f."a"` or `f.(a)`)

These operators may only be used where they can be entirely resolved from static analysis.

Since every function is implicitly generic, this allows for writing a function that iterates through the properties of an input and uses that as data. While this might seem fairly trivial, Loi has a very simple and extendable definition syntax. Taken to the extreme, this allows writing entire DSLs in pure Loi. For inspiration, look at the architecture of the canonical Loi parser.[^1] It's difficult to show a compact, useful example, but the syntax works like this:
```py
object foo | bar = "im a string!", baz = 16;

reflect_on x
    println(x?)
    properties = x.*
    for i : properties
        println(x.(i))

example = object(0)

# Prints:
# > ["foo"]
# > "im a string!"
# > 16
reflect_on(example)
```

[^1]: Currently unreleased
