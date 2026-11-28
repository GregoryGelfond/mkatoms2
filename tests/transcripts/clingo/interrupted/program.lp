pigeon(1..13).
hole(1..12).
{ in(P,H) : hole(H) } 1 :- pigeon(P).
:- in(P,H), in(Q,H), P < Q.
placed(P) :- in(P,H).
:- pigeon(P), P <= 10, not placed(P).
unplaced(P) :- pigeon(P), not placed(P).
:~ unplaced(P). [1,P]
#show unplaced/1.
