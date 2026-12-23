#!/bin/bash
# Sammelt die gebauten Plugins, signiert sie ohne Entwicklerkonto (ad hoc) und packt das ZIP.
set -e
BAU="$1"; HIER="$(cd "$(dirname "$0")" && pwd)"; Z="MUSII Maschinenraum"
rm -rf "$Z" MUSII-Maschinenraum-Mac.zip; mkdir -p "$Z/VST3" "$Z/AU"
while IFS= read -r p; do ditto "$p" "$Z/VST3/$(basename "$p")"; done < <(find "$BAU" -type d -name "MUSII *.vst3" -prune)
while IFS= read -r p; do ditto "$p" "$Z/AU/$(basename "$p")"; done < <(find "$BAU" -type d -name "MUSII *.component" -prune)
for p in "$Z"/VST3/*.vst3 "$Z"/AU/*.component; do
  b="$p/Contents/MacOS/$(basename "${p%.*}")"; strip -x "$b"; codesign --force --deep --timestamp=none -s - "$p"; codesign --verify --deep --strict "$p"
  echo "$(basename "$p"): $(lipo -archs "$b"), $(( $(stat -f %z "$b") / 1024 / 1024 )) MB, ab macOS $(vtool -show-build "$b" | awk '/minos/{print $2; exit}')"
done
cp "$HIER/Installieren.command" "$HIER/LIESMICH.txt" "$Z/"; chmod +x "$Z/Installieren.command"
ditto -c -k --sequesterRsrc --keepParent "$Z" MUSII-Maschinenraum-Mac.zip; ls -lh MUSII-Maschinenraum-Mac.zip
