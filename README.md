# mkatoms

mkatoms reformats the output of an answer-set solver: it puts the atoms of each answer set one per
line, ends each answer set with `::endmodel`, and drops the rest. It reads clingo, clingcon,
zetesis, DLV 2 and WASP.

## Examples

### Answer sets

`program.lp`:

```clingo
a :- not b.
b :- not a.
c :- a.
c :- b.
s("x y").
neg(-3).
f(g(1),"q\"z").
-d.
```

```console
$ clingo program.lp | mkatoms
s("x y")
f(g(1),"q\"z")
neg(-3)
-d
b
c
::endmodel
$ clingo program.lp | mkatoms -a
s("x y").
f(g(1),"q\"z").
neg(-3).
-d.
b.
c.
%%endmodel
$ clingo program.lp | mkatoms -ma
holds_in(s("x y"),1).
holds_in(f(g(1),"q\"z"),1).
holds_in(neg(-3),1).
holds_in(neg(d),1).
holds_in(b,1).
holds_in(c,1).
%%endmodel
$ clingo --enum-mode=brave program.lp | mkatoms
mkatoms: line 6: unsupported solver mode: Consequences: [6;7]
$ echo $?
3
```

### Optimal answer sets

`program.lp`:

```clingo
{in(1);in(2);in(3)} = 1.
:~ in(3). [1@1]
:~ in(X). [1@2, X]
```

```console
$ clingo --opt-mode=optN -n 0 program.lp | mkatoms
in(1)
::endmodel
in(2)
::endmodel
$ clingo --opt-mode=optN -n 0 program.lp | mkatoms -x
in(3)
::endmodel
in(1)
::endmodel
in(1)
::endmodel
in(2)
::endmodel
```

### No answer sets

`program.lp`:

```clingo
a.
:- a.
```

```console
$ clingo program.lp | mkatoms
*** no models found.
```

### clingcon

`program.lp`:

```clingo
&dom{1..3} = x.
&dom{1..3} = y.
&sum{x; y} = 4.
&minimize{x}.
```

```console
$ clingcon program.lp | mkatoms
clingcon_assignment(x,1)
clingcon_assignment(y,3)
::endmodel
```

## Options

```console
$ mkatoms --help
mkatoms [OPTION]... < SOLVER-OUTPUT

  -a, --facts              write each atom as a fact; marker %%endmodel
  -m, --meta-model         write entries as holds_in(E,K), K numbering the answer sets
  -n, --no-marker          omit the end-of-answer-set marker
  -x, --all-answer-sets    keep every reported answer set, not only the optimal ones
  -s, --solver=NAME        clingo | clingcon | zetesis | dlv | wasp   (default: recognise)
  -h, --help               print usage and exit
  -V, --version            print the version and exit
```

## Exit status

| Status | Meaning |
| --- | --- |
| `0` | The solver reached a conclusion, or the usage or the version was printed. |
| `1` | No conclusion: the search was cut short, the result is unknown, optimality was not proven, or the output ended early. |
| `2` | A usage error. |
| `3` | Refused: an unsupported solver mode, or a line mkatoms cannot read. |
| `4` | A failure to read or write, or memory exhausted. |

## Solvers

clingo 5.8.2, clingcon 5.2.1, zetesis 0.8.0, DLV 2.1.2 and WASP 2.0. mkatoms recognises the solver
from its output; `--solver` names it.

## Building

```sh
cmake -B build
cmake --build build
cmake --install build
```

This needs CMake 3.23 or later and a C++23 compiler. `pixi run gate` runs the development checks;
on macOS they also need Homebrew's `gcc` and `llvm`.

## Credit

mkatoms is Marcello Balduccini's, from its first version in 1999 to release 2.20 in 2024. This is a
new implementation. mkatoms 2.20 ships unmodified in [`original/`](original/), with his permission.

## Licence

MIT © 2026 Gregory Gelfond. See [LICENSE](LICENSE). The archive in `original/` keeps its own notice.
