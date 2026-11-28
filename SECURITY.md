# Security policy

## Supported versions

mkatoms is developed on `main`, and the supported version is the latest tagged release built from
it. Fixes land on `main` and ship in the next release; there is no separate maintenance branch.

## Reporting a vulnerability

Please report a suspected vulnerability privately, not as a public issue. Use GitHub's private
vulnerability reporting — the **Security** tab of the repository, then **Report a vulnerability** —
which opens a private advisory visible only to the maintainer.

Include what a maintainer needs to reproduce it: the input (a solver's transcript), the command line
or the library call, and what happened versus what you expected. Please allow a reasonable window
for an acknowledgement and a fix before any public disclosure.

## Scope

mkatoms reads a solver's transcript on standard input, and writes answer sets to standard output and
diagnostics to standard error; it runs no process, opens no file but the standard streams, and
treats its input as wholly adversarial. That input surface, what is defended at it, and what lies
outside the model are stated in the threat model of record,
[`docs/security/threat-model.md`](docs/security/threat-model.md), the right starting point for a
security review.

Reports of the following are especially in scope:

- **a plausible but wrong answer** — the one thing mkatoms exists to prevent: a non-optimal answer
  set written as optimal, or "no models found" for a run that reached no conclusion, with exit
  status 0;
- a crash, hang, or unbounded resource use reachable from any transcript — mkatoms aims to refuse
  what it cannot read as a typed refusal, and to bound its own memory and time, never to abort;
- a diagnostic through which input can drive the terminal or reorder how it displays, past the
  escaping of what the diagnostic quotes;
- an exit status that misstates what the run established.

The library and the command depend on the C++ standard library alone, with POSIX `read` and
`fileno` in the file source. The test and measurement libraries and the mutation tool, each pinned
by SHA-256, serve only the development builds and never enter the installed command; a report tied
to a specific toolchain or library version is welcome.
