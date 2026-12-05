# C++ gotchas

Things that cost time in this code base and aren't caught by the compiler.

## Two structs with the same name in `namespace blocktime` (milestone 22)

`dispatch_report.h` has a `blocktime::BoardRow` (the dispatch report's money rows). Milestone 22's plan named the
Flight Board's row `BoardRow` too, in another header. Each translation unit compiled cleanly and the linker said
nothing: it's an ODR violation, and MSVC merged the two types' inline functions (constructors, destructors, copies).
The tests crashed with an access violation (0xC0000005) on returning a row from a lambda, nowhere near the cause.

- Before naming a new struct, grep `src/` for `struct <Name> ` (and `class`).
- A crash inside a plain copy or return of a value type, in code that looks right, is worth this check first.
- The Flight Board's row is `FlightBoardRow`.
