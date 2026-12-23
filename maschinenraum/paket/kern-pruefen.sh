#!/bin/bash
# Prüft den Klangkern ohne Plugin-Hülle. Auf dem Mac für beide Prozessorarten.
set -e
cd "$(dirname "$0")/../core/tests"; Z=$(mktemp -d); trap 'rm -rf "$Z"' EXIT
arten=("" ); if [ "$(uname)" = Darwin ]; then arten=(arm64 x86_64); fi
jobs=(); namen=()
for a in "${arten[@]}"; do for t in "dynamics test_dynamics" "listen test_listen" "akkorde test_listen -DTEIL_AKKORDE" "synth test_synth" "zufall test_synth -DTEIL_FUZZ"; do
  read -r n f d <<< "$t"; ziel="$Z/$n$a"
  ( ${CXX:-c++} -std=c++20 -O3 ${a:+-arch $a} $d "$f.cpp" -o "$ziel" && ${a:+arch -$a} "$ziel" > "$ziel.txt" 2>&1 ) & jobs+=($!); namen+=("$n $a|$ziel.txt")
done; done
schlecht=0
for i in "${!jobs[@]}"; do IFS='|' read -r n log <<< "${namen[$i]}"; if wait "${jobs[$i]}"; then s=ok; else s=FEHLER; schlecht=1; fi; echo "$s  $n: $(tail -1 "$log" 2>/dev/null)"; grep FEHL "$log" 2>/dev/null || true; done
exit $schlecht
