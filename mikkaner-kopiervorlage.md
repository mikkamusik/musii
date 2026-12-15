# mikkaner – Kopiervorlage

Das Ableton-Set `mikkaner.als` (in `mikkaner.als.zip`) als reiner Text.
Jeder Block unten hat auf GitHub oben rechts einen **Kopieren-Knopf**.

Inhalt: [Eckdaten](#eckdaten) · [Song-Ablauf](#ablauf) · [Spuren](#spuren) · [Arrangement-Übersicht](#matrix) · [Clips pro Spur](#clips) · [Violine MIDI-Noten](#violine) · [Automation](#automation) · [Sample-Dateien](#dateien) · [Hinweise](#hinweise) · [Alles in einem Block](#alles)

<a id="eckdaten"></a>
## Eckdaten

Tempo, Taktart, Länge.

```text
PROJEKT: mikkaner (Ableton Live Set)
Erstellt mit: Ableton Live 12.1.10
Tempo: 130 BPM
Taktart: 4/4
Länge: 168 Takte (Takt 1 bis 169) = 5:10 min
Formteile (Locators): 15
Spuren: 9 (8 Audio, 1 MIDI)
Projektordner (Original): mikka burner Project
Audio-Stems liegen unter: Samples/Processed/Stems/
```

<a id="ablauf"></a>
## Song-Ablauf

Alle Formteile mit Takt und Zeit.

```text
Nr Abschnitt           Start    Ende     Takte  Zeit           
---------------------------------------------------------------
1  INTRO               T 1      T 9      8      0:00.0 - 0:14.8
2  GROOVE 1            T 9      T 25     16     0:14.8 - 0:44.3
3  REFRAIN 1           T 25     T 41     16     0:44.3 - 1:13.8
4  GROOVE 2            T 41     T 57     16     1:13.8 - 1:43.4
5  BREAK 1 - VIOLINE   T 57     T 65     8      1:43.4 - 1:58.2
6  BUILD 1             T 65     T 73     8      1:58.2 - 2:12.9
7  DROP 1              T 73     T 89     16     2:12.9 - 2:42.5
8  REFRAIN 2           T 89     T 105    16     2:42.5 - 3:12.0
9  GROOVE 3            T 105    T 109    4      3:12.0 - 3:19.4
10 BREAK 2 - VIOLINE   T 109    T 117    8      3:19.4 - 3:34.2
11 BUILD 2             T 117    T 121    4      3:34.2 - 3:41.5
12 FINAL REFRAIN       T 121    T 137    16     3:41.5 - 4:11.1
13 OUTRO               T 137    T 153    16     4:11.1 - 4:40.6
14 OUTRO FADE          T 153    T 157    4      4:40.6 - 4:48.0
15 FX TAIL             T 157    T 169    12     4:48.0 - 5:10.2

T = Takt (Ende = erster Takt des nächsten Abschnitts)
```

<a id="spuren"></a>
## Spuren

Name, Notiz, Status, Lautstärke, Datei.

```text
01 KICK  [Audio]
  Notiz:    Kick mit ruhigem Intro, Breaks und Ausklang.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/01_KICK.wav

02 PERCUSSION - SPARSE CLAP  [Audio]
  Notiz:    Hats und wenige leise Claps; keine dichten Clap-Rolls.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/02_PERCUSSION.wav

03 BASS  [Audio]
  Notiz:    Originalbass unter dem Refrain; instrumentaler Bass folgt der Akkordfolge.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/03_BASS.wav

04 ORIGINAL HARMONY  [Audio]
  Notiz:    Harmonik aus dem Original; Filterfahrten und Ducking bereits gerendert.
  Status:   AUS (Spur deaktiviert)
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/04_ORIGINAL_HARMONY.wav

05 REFRAIN - QUIET  [Audio]
  Notiz:    Nur gesungener Refrain, kein Rap. Weitere 8 dB leiser als Revision 2.
  Status:   AN
  Volume:   -2.7 dB   Pan: Mitte
  Datei:    Samples/Processed/Consolidate/GROOVE 1 [2026-10-07 001107].wav

06 VIOLIN - BREAKS  [Audio]
  Notiz:    Gesampelte akustische Violine; lange Akkordtoene in den beiden Breaks.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/06_VIOLIN.wav

07 FX - TRANSITIONS  [Audio]
  Notiz:    Gefilterte Echo- und Halltails, Reverse-Einsaetze, Riser und Downlifter.
  Status:   AUS (Spur deaktiviert)
  Volume:   +3.7 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/07_FX.wav

08 OPTIONAL SYNTH - MUTED  [Audio]
  Notiz:    Zusaetzliche Synthstabs bewusst deaktiviert; nicht Teil des Masters.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/08_OPTIONAL_SYNTH_MUTED.wav

09 VIOLIN MIDI - GUIDE ONLY  [MIDI]
  Notiz:    Noten der Violine zum Bearbeiten. Kein Instrument geladen; beim Ersetzen der Audio-Violine die Spur 06 deaktivieren.
  Status:   AUS (Spur deaktiviert)
  Volume:   +0.0 dB   Pan: Mitte
  Instrument: keins geladen (nur Noten)
```

<a id="matrix"></a>
## Arrangement-Übersicht

Spuren × Abschnitte auf einen Blick.

```text
Welche Spur spielt wo?  ■ = ganzer Abschnitt   ◧ = teilweise   · = Pause

Abschnitt         01 02 03 04 05 06 07 08 09
INTRO              ■  ■  ·  ·  ·  ·  ·  ·  ·
GROOVE 1           ■  ■  ■  ■  ·  ·  ■  ■  ·
REFRAIN 1          ■  ■  ■  ■  ·  ·  ■  ■  ·
GROOVE 2           ■  ■  ■  ■  ◧  ◧  ■  ■  ·
BREAK 1 - VIOLINE  ·  ·  ■  ■  ■  ■  ■  ■  ■
BUILD 1            ◧  ■  ·  ■  ■  ■  ■  ■  ■
DROP 1             ■  ■  ■  ■  ■  ■  ■  ■  ·
REFRAIN 2          ◧  ■  ■  ■  ■  ◧  ■  ■  ·
GROOVE 3           ■  ■  ■  ·  ■  ■  ·  ◧  ■
BREAK 2 - VIOLINE  ◧  ·  ·  ■  ■  ■  ·  ·  ■
BUILD 2            ◧  ■  ·  ■  ■  ·  ·  ■  ■
FINAL REFRAIN      ■  ■  ■  ■  ■  ·  ■  ■  ·
OUTRO              ■  ■  ■  ■  ·  ■  ■  ■  ·
OUTRO FADE         ■  ■  ·  ·  ·  ■  ■  ·  ·
FX TAIL            ·  ◧  ·  ·  ·  ■  ·  ·  ·

01 = 01 KICK
02 = 02 PERCUSSION - SPARSE CLAP
03 = 03 BASS
04 = 04 ORIGINAL HARMONY
05 = 05 REFRAIN - QUIET
06 = 06 VIOLIN - BREAKS
07 = 07 FX - TRANSITIONS
08 = 08 OPTIONAL SYNTH - MUTED
09 = 09 VIOLIN MIDI - GUIDE ONLY
```

<a id="clips"></a>
## Clips pro Spur

Genaue Positionen jedes Clips.

```text
01 KICK
  T 1.1.1     bis T 9.1.1     INTRO
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 72.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 101.1.1   REFRAIN 2
  T 105.1.1   bis T 109.1.1   GROOVE 3
  T 109.1.1   bis T 116.4.1   BREAK 2 - VIOLINE
  T 120.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO
  T 153.1.1   bis T 157.1.1   OUTRO FADE

02 PERCUSSION - SPARSE CLAP
  T 1.1.1     bis T 9.1.1     INTRO
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 105.1.1   bis T 109.1.1   GROOVE 3
  T 117.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO
  T 153.1.1   bis T 157.1.1   OUTRO FADE
  T 157.1.1   bis T 158.1.2   FX TAIL

03 BASS
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 105.1.1   bis T 109.1.1   GROOVE 3
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO

04 ORIGINAL HARMONY
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 109.1.1   bis T 117.1.1   BREAK 2 - VIOLINE
  T 117.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO

05 REFRAIN - QUIET
  T 56.1.1    bis T 137.1.1   GROOVE 1 [2026-10-07 001107]  (Clip-Gain -20.9 dB)

06 VIOLIN - BREAKS
  T 49.1.1    bis T 57.1.1    BREAK 1 - VIOLINE
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 80.1.1    BUILD 1
  T 80.1.1    bis T 85.1.1    BUILD 1
  T 85.1.1    bis T 90.1.1    BUILD 1
  T 105.1.1   bis T 113.1.1   BREAK 2 - VIOLINE
  T 113.1.1   bis T 117.1.1   BUILD 2
  T 137.1.1   bis T 145.1.1   BREAK 1 - VIOLINE
  T 145.1.1   bis T 153.1.1   BUILD 1
  T 153.1.1   bis T 160.1.1   BUILD 1
  T 160.1.1   bis T 165.1.1   BUILD 1
  T 165.1.1   bis T 169.1.1   BUILD 1

07 FX - TRANSITIONS
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO
  T 153.1.1   bis T 157.1.1   OUTRO FADE

08 OPTIONAL SYNTH - MUTED
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 117.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO

09 VIOLIN MIDI - GUIDE ONLY
  T 57.1.1    bis T 73.1.1    VIOLIN BREAK 1 - MIDI GUIDE
  T 105.1.1   bis T 121.1.1   VIOLIN BREAK 2 - MIDI GUIDE
```

<a id="violine"></a>
## Violine MIDI-Noten

Alle Noten der Guide-Spur.

```text
09 VIOLIN MIDI - GUIDE ONLY  (Ableton-Notation: C3 = MIDI 60)

VIOLIN BREAK 1 - MIDI GUIDE
  Position  Ton   dt.  MIDI  Länge           Vel 
  57.1.1    C4    C    72    5.40 Schläge    67
  58.3.1    D#4   Es   75    5.40 Schläge    63
  60.1.1    A#3   B    70    5.40 Schläge    64
  61.3.1    G#3   As   68    5.40 Schläge    66
  63.1.1    C4    C    72    5.40 Schläge    67
  64.3.1    D#4   Es   75    5.40 Schläge    66
  66.1.1    A#3   B    70    5.40 Schläge    67
  67.3.1    G#3   As   68    5.40 Schläge    70
  69.1.1    G#3   As   68    14.80 Schläge   70
VIOLIN BREAK 2 - MIDI GUIDE
  Position  Ton   dt.  MIDI  Länge           Vel 
  109.1.1   A#3   B    70    1.50 Schläge    62
  109.3.1   G#3   As   68    5.40 Schläge    63
  111.1.1   C4    C    72    5.40 Schläge    64
  112.3.1   D#4   Es   75    5.40 Schläge    62
  114.1.1   A#3   B    70    5.40 Schläge    63
  115.3.1   G#3   As   68    5.40 Schläge    66
  117.1.1   G#3   As   68    14.80 Schläge   67

Tonfolge (deutsch): C - Es - B - As - C - Es - B - As - B - As - C - Es - B - As
```

<a id="automation"></a>
## Automation

Lautstärke- und An/Aus-Kurven.

```text
04 ORIGINAL HARMONY: Spur-Aktivierung (An/Aus) automatisiert
  durchgehend AUS (2 Punkte, alle gleich)

06 VIOLIN - BREAKS: Lautstärke-Automation (25 Punkte, Sprünge = zwei Punkte auf demselben Takt)
  Startwert: +0.0 dB
  T 31.1.1    +0.0 dB
  T 47.1.1    -14.8 dB
  T 49.1.1    -29.0 dB
  T 55.1.1    -10.7 dB
  T 56.1.1    -10.0 dB
  T 57.1.1    -10.7 dB
  T 57.1.1    -30.0 dB
  T 59.1.1    -3.0 dB
  T 64.1.1    -1.4 dB
  T 76.1.1    -2.6 dB
  T 80.1.1    -4.0 dB
  T 83.1.1    -4.0 dB
  T 97.1.1    -10.0 dB
  T 105.1.1   -7.0 dB
  T 117.1.1   -4.2 dB
  T 137.1.1   -4.2 dB
  T 137.1.1   -29.0 dB
  T 144.1.1   -1.0 dB
  T 156.1.1   -2.6 dB
  T 160.1.1   -4.0 dB
  T 163.1.1   -4.0 dB
  T 165.1.1   -27.0 dB
  T 165.1.1   -4.0 dB
  T 169.1.1   -19.7 dB
  T 169.1.1   -4.2 dB

07 FX - TRANSITIONS: Spur-Aktivierung (An/Aus) automatisiert
  durchgehend AUS (3 Punkte, alle gleich)
```

<a id="dateien"></a>
## Sample-Dateien

Diese Audiodateien braucht das Set.

```text
Benötigte Audiodateien (relativ zum Projektordner 'mikka burner Project'):

Samples/Processed/Stems/01_KICK.wav
Samples/Processed/Stems/02_PERCUSSION.wav
Samples/Processed/Stems/03_BASS.wav
Samples/Processed/Stems/04_ORIGINAL_HARMONY.wav
Samples/Processed/Consolidate/GROOVE 1 [2026-10-07 001107].wav
Samples/Processed/Stems/06_VIOLIN.wav
Samples/Processed/Stems/07_FX.wav
Samples/Processed/Stems/08_OPTIONAL_SYNTH_MUTED.wav
```

<a id="hinweise"></a>
## Hinweise

Auffälligkeiten im gespeicherten Zustand.

```text
Gespeicherter Zustand der Spuren (vor dem Export prüfen):

- 08 OPTIONAL SYNTH - MUTED: heißt 'MUTED', ist im Set aber AKTIV (Spur-Schalter an).
- 04 ORIGINAL HARMONY: Spur ist im Set DEAKTIVIERT (Spur-Schalter aus).
- 07 FX - TRANSITIONS: Spur ist im Set DEAKTIVIERT (Spur-Schalter aus).
- 06 VIOLIN - BREAKS: läuft bis Takt 169 (5:10) – 12 Takte über den Locator 'FX TAIL' (Takt 157) hinaus. Alle anderen Spuren enden spätestens bei Takt 158.
```

<a id="alles"></a>
## Alles in einem Block

Der komplette Text auf einmal.

```text
=== ECKDATEN ===
PROJEKT: mikkaner (Ableton Live Set)
Erstellt mit: Ableton Live 12.1.10
Tempo: 130 BPM
Taktart: 4/4
Länge: 168 Takte (Takt 1 bis 169) = 5:10 min
Formteile (Locators): 15
Spuren: 9 (8 Audio, 1 MIDI)
Projektordner (Original): mikka burner Project
Audio-Stems liegen unter: Samples/Processed/Stems/

=== SONG-ABLAUF ===
Nr Abschnitt           Start    Ende     Takte  Zeit           
---------------------------------------------------------------
1  INTRO               T 1      T 9      8      0:00.0 - 0:14.8
2  GROOVE 1            T 9      T 25     16     0:14.8 - 0:44.3
3  REFRAIN 1           T 25     T 41     16     0:44.3 - 1:13.8
4  GROOVE 2            T 41     T 57     16     1:13.8 - 1:43.4
5  BREAK 1 - VIOLINE   T 57     T 65     8      1:43.4 - 1:58.2
6  BUILD 1             T 65     T 73     8      1:58.2 - 2:12.9
7  DROP 1              T 73     T 89     16     2:12.9 - 2:42.5
8  REFRAIN 2           T 89     T 105    16     2:42.5 - 3:12.0
9  GROOVE 3            T 105    T 109    4      3:12.0 - 3:19.4
10 BREAK 2 - VIOLINE   T 109    T 117    8      3:19.4 - 3:34.2
11 BUILD 2             T 117    T 121    4      3:34.2 - 3:41.5
12 FINAL REFRAIN       T 121    T 137    16     3:41.5 - 4:11.1
13 OUTRO               T 137    T 153    16     4:11.1 - 4:40.6
14 OUTRO FADE          T 153    T 157    4      4:40.6 - 4:48.0
15 FX TAIL             T 157    T 169    12     4:48.0 - 5:10.2

T = Takt (Ende = erster Takt des nächsten Abschnitts)

=== SPUREN ===
01 KICK  [Audio]
  Notiz:    Kick mit ruhigem Intro, Breaks und Ausklang.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/01_KICK.wav

02 PERCUSSION - SPARSE CLAP  [Audio]
  Notiz:    Hats und wenige leise Claps; keine dichten Clap-Rolls.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/02_PERCUSSION.wav

03 BASS  [Audio]
  Notiz:    Originalbass unter dem Refrain; instrumentaler Bass folgt der Akkordfolge.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/03_BASS.wav

04 ORIGINAL HARMONY  [Audio]
  Notiz:    Harmonik aus dem Original; Filterfahrten und Ducking bereits gerendert.
  Status:   AUS (Spur deaktiviert)
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/04_ORIGINAL_HARMONY.wav

05 REFRAIN - QUIET  [Audio]
  Notiz:    Nur gesungener Refrain, kein Rap. Weitere 8 dB leiser als Revision 2.
  Status:   AN
  Volume:   -2.7 dB   Pan: Mitte
  Datei:    Samples/Processed/Consolidate/GROOVE 1 [2026-10-07 001107].wav

06 VIOLIN - BREAKS  [Audio]
  Notiz:    Gesampelte akustische Violine; lange Akkordtoene in den beiden Breaks.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/06_VIOLIN.wav

07 FX - TRANSITIONS  [Audio]
  Notiz:    Gefilterte Echo- und Halltails, Reverse-Einsaetze, Riser und Downlifter.
  Status:   AUS (Spur deaktiviert)
  Volume:   +3.7 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/07_FX.wav

08 OPTIONAL SYNTH - MUTED  [Audio]
  Notiz:    Zusaetzliche Synthstabs bewusst deaktiviert; nicht Teil des Masters.
  Status:   AN
  Volume:   +0.0 dB   Pan: Mitte
  Datei:    Samples/Processed/Stems/08_OPTIONAL_SYNTH_MUTED.wav

09 VIOLIN MIDI - GUIDE ONLY  [MIDI]
  Notiz:    Noten der Violine zum Bearbeiten. Kein Instrument geladen; beim Ersetzen der Audio-Violine die Spur 06 deaktivieren.
  Status:   AUS (Spur deaktiviert)
  Volume:   +0.0 dB   Pan: Mitte
  Instrument: keins geladen (nur Noten)

=== ARRANGEMENT-ÜBERSICHT ===
Welche Spur spielt wo?  ■ = ganzer Abschnitt   ◧ = teilweise   · = Pause

Abschnitt         01 02 03 04 05 06 07 08 09
INTRO              ■  ■  ·  ·  ·  ·  ·  ·  ·
GROOVE 1           ■  ■  ■  ■  ·  ·  ■  ■  ·
REFRAIN 1          ■  ■  ■  ■  ·  ·  ■  ■  ·
GROOVE 2           ■  ■  ■  ■  ◧  ◧  ■  ■  ·
BREAK 1 - VIOLINE  ·  ·  ■  ■  ■  ■  ■  ■  ■
BUILD 1            ◧  ■  ·  ■  ■  ■  ■  ■  ■
DROP 1             ■  ■  ■  ■  ■  ■  ■  ■  ·
REFRAIN 2          ◧  ■  ■  ■  ■  ◧  ■  ■  ·
GROOVE 3           ■  ■  ■  ·  ■  ■  ·  ◧  ■
BREAK 2 - VIOLINE  ◧  ·  ·  ■  ■  ■  ·  ·  ■
BUILD 2            ◧  ■  ·  ■  ■  ·  ·  ■  ■
FINAL REFRAIN      ■  ■  ■  ■  ■  ·  ■  ■  ·
OUTRO              ■  ■  ■  ■  ·  ■  ■  ■  ·
OUTRO FADE         ■  ■  ·  ·  ·  ■  ■  ·  ·
FX TAIL            ·  ◧  ·  ·  ·  ■  ·  ·  ·

01 = 01 KICK
02 = 02 PERCUSSION - SPARSE CLAP
03 = 03 BASS
04 = 04 ORIGINAL HARMONY
05 = 05 REFRAIN - QUIET
06 = 06 VIOLIN - BREAKS
07 = 07 FX - TRANSITIONS
08 = 08 OPTIONAL SYNTH - MUTED
09 = 09 VIOLIN MIDI - GUIDE ONLY

=== CLIPS PRO SPUR ===
01 KICK
  T 1.1.1     bis T 9.1.1     INTRO
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 72.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 101.1.1   REFRAIN 2
  T 105.1.1   bis T 109.1.1   GROOVE 3
  T 109.1.1   bis T 116.4.1   BREAK 2 - VIOLINE
  T 120.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO
  T 153.1.1   bis T 157.1.1   OUTRO FADE

02 PERCUSSION - SPARSE CLAP
  T 1.1.1     bis T 9.1.1     INTRO
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 105.1.1   bis T 109.1.1   GROOVE 3
  T 117.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO
  T 153.1.1   bis T 157.1.1   OUTRO FADE
  T 157.1.1   bis T 158.1.2   FX TAIL

03 BASS
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 105.1.1   bis T 109.1.1   GROOVE 3
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO

04 ORIGINAL HARMONY
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 109.1.1   bis T 117.1.1   BREAK 2 - VIOLINE
  T 117.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO

05 REFRAIN - QUIET
  T 56.1.1    bis T 137.1.1   GROOVE 1 [2026-10-07 001107]  (Clip-Gain -20.9 dB)

06 VIOLIN - BREAKS
  T 49.1.1    bis T 57.1.1    BREAK 1 - VIOLINE
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 80.1.1    BUILD 1
  T 80.1.1    bis T 85.1.1    BUILD 1
  T 85.1.1    bis T 90.1.1    BUILD 1
  T 105.1.1   bis T 113.1.1   BREAK 2 - VIOLINE
  T 113.1.1   bis T 117.1.1   BUILD 2
  T 137.1.1   bis T 145.1.1   BREAK 1 - VIOLINE
  T 145.1.1   bis T 153.1.1   BUILD 1
  T 153.1.1   bis T 160.1.1   BUILD 1
  T 160.1.1   bis T 165.1.1   BUILD 1
  T 165.1.1   bis T 169.1.1   BUILD 1

07 FX - TRANSITIONS
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO
  T 153.1.1   bis T 157.1.1   OUTRO FADE

08 OPTIONAL SYNTH - MUTED
  T 9.1.1     bis T 25.1.1    GROOVE 1
  T 25.1.1    bis T 41.1.1    REFRAIN 1
  T 41.1.1    bis T 57.1.1    GROOVE 2
  T 57.1.1    bis T 65.1.1    BREAK 1 - VIOLINE
  T 65.1.1    bis T 73.1.1    BUILD 1
  T 73.1.1    bis T 89.1.1    DROP 1
  T 89.1.1    bis T 105.1.1   REFRAIN 2
  T 117.1.1   bis T 121.1.1   BUILD 2
  T 121.1.1   bis T 137.1.1   FINAL REFRAIN
  T 137.1.1   bis T 153.1.1   OUTRO

09 VIOLIN MIDI - GUIDE ONLY
  T 57.1.1    bis T 73.1.1    VIOLIN BREAK 1 - MIDI GUIDE
  T 105.1.1   bis T 121.1.1   VIOLIN BREAK 2 - MIDI GUIDE

=== VIOLINE MIDI-NOTEN ===
09 VIOLIN MIDI - GUIDE ONLY  (Ableton-Notation: C3 = MIDI 60)

VIOLIN BREAK 1 - MIDI GUIDE
  Position  Ton   dt.  MIDI  Länge           Vel 
  57.1.1    C4    C    72    5.40 Schläge    67
  58.3.1    D#4   Es   75    5.40 Schläge    63
  60.1.1    A#3   B    70    5.40 Schläge    64
  61.3.1    G#3   As   68    5.40 Schläge    66
  63.1.1    C4    C    72    5.40 Schläge    67
  64.3.1    D#4   Es   75    5.40 Schläge    66
  66.1.1    A#3   B    70    5.40 Schläge    67
  67.3.1    G#3   As   68    5.40 Schläge    70
  69.1.1    G#3   As   68    14.80 Schläge   70
VIOLIN BREAK 2 - MIDI GUIDE
  Position  Ton   dt.  MIDI  Länge           Vel 
  109.1.1   A#3   B    70    1.50 Schläge    62
  109.3.1   G#3   As   68    5.40 Schläge    63
  111.1.1   C4    C    72    5.40 Schläge    64
  112.3.1   D#4   Es   75    5.40 Schläge    62
  114.1.1   A#3   B    70    5.40 Schläge    63
  115.3.1   G#3   As   68    5.40 Schläge    66
  117.1.1   G#3   As   68    14.80 Schläge   67

Tonfolge (deutsch): C - Es - B - As - C - Es - B - As - B - As - C - Es - B - As

=== AUTOMATION ===
04 ORIGINAL HARMONY: Spur-Aktivierung (An/Aus) automatisiert
  durchgehend AUS (2 Punkte, alle gleich)

06 VIOLIN - BREAKS: Lautstärke-Automation (25 Punkte, Sprünge = zwei Punkte auf demselben Takt)
  Startwert: +0.0 dB
  T 31.1.1    +0.0 dB
  T 47.1.1    -14.8 dB
  T 49.1.1    -29.0 dB
  T 55.1.1    -10.7 dB
  T 56.1.1    -10.0 dB
  T 57.1.1    -10.7 dB
  T 57.1.1    -30.0 dB
  T 59.1.1    -3.0 dB
  T 64.1.1    -1.4 dB
  T 76.1.1    -2.6 dB
  T 80.1.1    -4.0 dB
  T 83.1.1    -4.0 dB
  T 97.1.1    -10.0 dB
  T 105.1.1   -7.0 dB
  T 117.1.1   -4.2 dB
  T 137.1.1   -4.2 dB
  T 137.1.1   -29.0 dB
  T 144.1.1   -1.0 dB
  T 156.1.1   -2.6 dB
  T 160.1.1   -4.0 dB
  T 163.1.1   -4.0 dB
  T 165.1.1   -27.0 dB
  T 165.1.1   -4.0 dB
  T 169.1.1   -19.7 dB
  T 169.1.1   -4.2 dB

07 FX - TRANSITIONS: Spur-Aktivierung (An/Aus) automatisiert
  durchgehend AUS (3 Punkte, alle gleich)

=== SAMPLE-DATEIEN ===
Benötigte Audiodateien (relativ zum Projektordner 'mikka burner Project'):

Samples/Processed/Stems/01_KICK.wav
Samples/Processed/Stems/02_PERCUSSION.wav
Samples/Processed/Stems/03_BASS.wav
Samples/Processed/Stems/04_ORIGINAL_HARMONY.wav
Samples/Processed/Consolidate/GROOVE 1 [2026-10-07 001107].wav
Samples/Processed/Stems/06_VIOLIN.wav
Samples/Processed/Stems/07_FX.wav
Samples/Processed/Stems/08_OPTIONAL_SYNTH_MUTED.wav

=== HINWEISE ===
Gespeicherter Zustand der Spuren (vor dem Export prüfen):

- 08 OPTIONAL SYNTH - MUTED: heißt 'MUTED', ist im Set aber AKTIV (Spur-Schalter an).
- 04 ORIGINAL HARMONY: Spur ist im Set DEAKTIVIERT (Spur-Schalter aus).
- 07 FX - TRANSITIONS: Spur ist im Set DEAKTIVIERT (Spur-Schalter aus).
- 06 VIOLIN - BREAKS: läuft bis Takt 169 (5:10) – 12 Takte über den Locator 'FX TAIL' (Takt 157) hinaus. Alle anderen Spuren enden spätestens bei Takt 158.
```
