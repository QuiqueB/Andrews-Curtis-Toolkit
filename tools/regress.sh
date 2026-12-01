#!/bin/sh
# Regression: our canonical form / neighbour generator must reproduce published numbers exactly,
# and a greedy solve must produce a path that the independent checkers accept.
B=build; D=data; fail=0
check() {  # name expected actual
  if [ "$2" = "$3" ]; then echo "PASS  $1 = $3"; else echo "FAIL  $1: expected $2, got $3"; fail=1; fi
}
n() { $B/census component --cap 24 --pres "$1" 2>/dev/null | sed -n 's/.*states = \([0-9]*\).*/\1/p'; }
check "AK(3) component, total length <= 24 (Carreras 2026)" 1532732 "$(n $D/ak3.txt)"
check "P1 component, total length <= 24"                     135892  "$(n $D/P1.txt)"
check "P6 component, total length <= 24"                     135892  "$(n $D/P6.txt)"
check "P2 component, total length <= 24"                     168304  "$(n $D/P2.txt)"
check "P5 component, total length <= 24"                     168304  "$(n $D/P5.txt)"
$B/greedy $D/ms7.txt --max-nodes 500000 --shorten --shorten-time 30 --out /tmp/ms7.moves > /tmp/ms7.log
check "greedy solves MS(7,w*)" "SOLVED" "$(grep -o 'SOLVED' /tmp/ms7.log | head -1)"
check "ac_check accepts the MS(7,w*) path" "RESULT: PASS" "$($B/ac_check $D/ms7.txt /tmp/ms7.moves | tail -1)"
exit $fail
