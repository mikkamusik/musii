# Free Sample Finder – Max-for-Live-Device für Ableton

Ein **Max Instrument**, das du auf eine **MIDI-Spur** ziehst. Damit suchst du freie Samples und Loops, hörst sie direkt im Device vor und fügst sie mit einem Klick als Audio-Clip in dein Set ein.
**Kostenlos, ohne Registrierung und ohne API-Schlüssel.**


## Was es kann

| Funktion | Details |
|---|---|
| 🔎 Suche | Freitext, z. B. `techno kick 130`, `rumble loop`, `industrial hat`, `909 clap` |
| 📚 Quellen | **Openverse** (enthält Freesound, ccMixter, Jamendo, Wikimedia) und als Fallback **archive.org** (Sample-Packs werden in Einzeldateien aufgeteilt) |
| ⚖️ Lizenzfilter | **CC0 (release-sicher)** · Kommerziell erlaubt · Alle Lizenzen |
| 🎚️ Typ-Filter | Alles · Loops · One-Shots |
| 🎧 Vorhören | Klick auf einen Treffer lädt und spielt ihn sofort ab (Lautstärke-Regler „Vol“) |
| 🎹 MIDI | Jede MIDI-Note auf der Spur triggert das geladene Sample |
| ➕ Einfügen | **Session**: nächster freier Clip-Slot (bevorzugt in der ausgewählten Szene) · **Arrange**: an der Playhead-Position |
| 📝 Lizenz-Log | Jede eingefügte Datei wird mit Urheber, Lizenz und Quelle in `LICENSES.txt` protokolliert |

Die Dateien landen in deiner User Library unter
`User Library/Samples/Free Sample Finder/` und erscheinen damit auch im Live-Browser.

## Installation (2 Minuten)

Voraussetzung: **Ableton Live 12 Suite** (oder Standard + Max for Live). Max 8.6 oder neuer ist in Live 12 enthalten.

1. Den kompletten Ordner `FreeSampleFinder` herunterladen (alle Dateien müssen **zusammen** im selben Ordner bleiben):
   - `FreeSampleFinder.amxd`
   - `fsf_node.js`
   - `fsf_live.js`
   - `package.json`
2. Den Ordner z. B. nach `Music/Ableton/User Library/Presets/Instruments/Max Instrument/` kopieren.
3. In Live: **MIDI-Spur** anlegen → im Browser unter *User Library* `FreeSampleFinder.amxd` auf die Spur ziehen.
4. Suchbegriff eintippen → **Enter** oder **Suchen**.

> Falls Live beim Laden „fsf_node.js not found“ meldet: Device-Editor öffnen (Schraubenschlüssel-Symbol) und das Device einmal speichern (Cmd/Strg + S). Max findet dann die Skripte im selben Ordner.

## Bedienung

1. **Suchbegriff** eingeben, Enter drücken.
2. **Lizenz** wählen – für Releases auf Labels bleib bei **CC0**. Bei *CC BY* musst du den Urheber nennen (steht in `LICENSES.txt`), *NC*-Lizenzen (nicht kommerziell) zeigt das Device mit Warnung an.
3. Treffer **anklicken** → wird geladen und sofort vorgehört.
4. **Session/Arrange** umschalten, dann **EINFÜGEN**.
   - Ist eine Audiospur ausgewählt, landet der Clip dort.
   - Ist eine MIDI-Spur ausgewählt (z. B. die mit dem Device), legt das Device rechts daneben die Audiospur **„Free Samples“** an und benutzt sie danach weiter.
5. `<` / `>` blättert durch weitere Trefferseiten.

## Tipps für Raw/Hard Techno

- Suchbegriffe auf Englisch funktionieren am besten: `kick`, `rumble`, `industrial`, `metallic hit`, `noise`, `hat loop 135`, `909`, `808`, `field recording`.
- One-Shots (Kicks, Hits) eignen sich als Layer-Material: Clip auf die Audiospur, Rechtsklick → *In neue MIDI-Spur mit Simpler umwandeln*.
- Nach dem Einfügen **Warp** prüfen: Loops mit BPM im Namen auf *Beats* oder *Complex*, One-Shots Warp aus.
- Bevor du Layer in deine Kick-Kette einbaust: 4 Takte auf eine Audiospur resamplen und die Wellenform (Transient, Phase zum Sub) kontrollieren.

## Wichtig zu wissen

- **Freesound-Treffer kommen als hochwertige MP3-Vorschau** (die Original-WAVs gibt es bei Freesound nur mit Login). archive.org liefert, wenn vorhanden, WAV/FLAC.
- **Openverse** hat ohne Anmeldung ein Abfragelimit pro IP. Wird es erreicht, schaltet das Device automatisch auf archive.org um.
- **Einfügen per Klick braucht Live 12.** In Live 11 funktionieren Suche, Vorhören und Download – die Datei dann aus dem Browser-Ordner *Free Sample Finder* ziehen.
- Lizenzangaben stammen von den Quellen. Für kommerzielle Releases die Quelle (Link in `LICENSES.txt`) im Zweifel kurz selbst prüfen.

## Dateien

| Datei | Zweck |
|---|---|
| `FreeSampleFinder.amxd` | Das Device (Max Instrument) |
| `FreeSampleFinder.maxpat` | Derselbe Patch als offene Max-Datei |
| `fsf_node.js` | Suche, Download, Lizenz-Log (Node for Max, nur Node-Bordmittel) |
| `fsf_live.js` | Einfügen in Live über die Live API |
| `build_device.py` | Erzeugt `.amxd` und `.maxpat` neu: `python3 build_device.py` |
