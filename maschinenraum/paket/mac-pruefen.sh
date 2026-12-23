#!/bin/bash
# Prüft die Plugins aus dem Paketordner: pluginval (VST3 und AU) und Apples auval.
B="${1:-berichte}"; mkdir -p "$B"; Z="MUSII Maschinenraum"; schlecht=0
K="$HOME/Library/Audio/Plug-Ins/Components"; mkdir -p "$K"; for p in "$Z"/AU/*.component; do ditto "$p" "$K/$(basename "$p")"; done; killall -9 AudioComponentRegistrar 2>/dev/null; sleep 3
if [ ! -d pv ]; then curl -fsSL -o pv.zip https://github.com/Tracktion/pluginval/releases/latest/download/pluginval_macOS.zip && ditto -x -k pv.zip pv; fi
PV="pv/pluginval.app/Contents/MacOS/pluginval"
for p in "$Z"/VST3/*.vst3 "$K"/MUSII*.component; do
  n=$(basename "$p"); if "$PV" --strictness-level 8 --timeout-ms 120000 --validate-in-process --validate "$p" > "$B/$n.txt" 2>&1; then echo "ok      pluginval  $n"; else echo "FEHLER  pluginval  $n"; schlecht=1; tail -30 "$B/$n.txt"; fi
done
for p in "$Z"/AU/*.component; do
  n=$(basename "$p" .component); L="$p/Contents/Info.plist"; t=$(/usr/libexec/PlistBuddy -c "Print :AudioComponents:0:type" "$L"); c=$(/usr/libexec/PlistBuddy -c "Print :AudioComponents:0:subtype" "$L")
  if auval -v "$t" "$c" Musi > "$B/auval-$n.txt" 2>&1; then echo "ok      auval      $n ($t $c)"; else echo "FEHLER  auval      $n ($t $c)"; schlecht=1; tail -40 "$B/auval-$n.txt"; fi
done
exit $schlecht
