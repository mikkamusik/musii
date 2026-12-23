#!/bin/bash
# Doppelklick kopiert die Plugins in deinen Benutzerordner. Es wird kein Passwort gebraucht.
cd "$(dirname "$0")" || exit 1
V="$HOME/Library/Audio/Plug-Ins/VST3"; A="$HOME/Library/Audio/Plug-Ins/Components"; mkdir -p "$V" "$A"
echo; echo "  MUSII Maschinenraum wird installiert"; echo
fehler=0
kopiere() { local von="$1" nach="$2" n; n="$(basename "$von")"; case "$n" in "MUSII "*) ;; *) return;; esac; rm -rf "${nach:?}/$n"; if ditto "$von" "$nach/$n"; then xattr -dr com.apple.quarantine "$nach/$n" 2>/dev/null; echo "  fertig: $n"; else echo "  FEHLER: $n"; fehler=1; fi; }
for p in VST3/*.vst3; do [ -d "$p" ] && kopiere "$p" "$V"; done
for p in AU/*.component; do [ -d "$p" ] && kopiere "$p" "$A"; done
killall -9 AudioComponentRegistrar 2>/dev/null
echo
if [ $fehler = 0 ]; then
  echo "  Fertig. In Ableton Live: Einstellungen > Plug-Ins > VST3-Plug-In-Systemordner"
  echo "  bzw. Audio Units einschalten und auf \"Neu scannen\" klicken."
  echo "  Die Plugins stehen dann im Browser unter Plug-Ins > MUSII."
else echo "  Mindestens ein Plugin wurde nicht kopiert. Bitte schließe Live und starte die Datei noch einmal."; fi
echo; [ "$1" = "--ohne-pause" ] || read -r -p "  Enter schließt dieses Fenster. "
exit $fehler
