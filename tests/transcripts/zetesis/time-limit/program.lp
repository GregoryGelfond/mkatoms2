{ a; b }.
pigeon(1..11).
hole(1..10).
{ in(P,H) : hole(H) } = 1 :- pigeon(P), a.
:- in(P,H), in(Q,H), P < Q.
#show a/0.
#show b/0.
