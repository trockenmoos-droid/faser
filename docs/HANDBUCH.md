# FASER – Handbuch (v1.0)

FASER ist ein Textur-Synth aus Papier. Die Klangquelle ist ein Scan von handgeschöpftem Papier
(Büttenpapier). Ein Lesekopf fährt langsam durch die Faserstruktur, und aus dem, was er dort
findet, entstehen Wellenformen, feines Rauschen und Knistern. Der Charakter ist leise, nah und
haptisch: man hört das Papier.

FASER ist kein Wavetable-Pad (das ist MOOS) und kein Mikrosampling-Effekt (das ist SALZKORN),
sondern ein spielbares Instrument aus Papierstruktur.

## Wie das Papier klingt

Rund um den Lesekopf liegt der **Lesestreifen**. Aus ihm liest FASER auf drei Arten:

| Quelle | was gelesen wird | wie es klingt |
|---|---|---|
| **Wellen** | eine Bildzeile quer zum Weg, so breit wie der Streifen, wird zu einer Schwingung | gestimmter Ton; die Klangfarbe wandert, während der Kopf weiterfährt |
| **Rauschen** | ein kleiner Kritzel-Leser reibt rund um den Kopf über das Papier | gefärbtes Rauschen aus den Helligkeitsschwankungen der Fasern |
| **Knistern** | dichte Fasern und Einschlüsse (Knoten, Pflanzenteile, Moos) unter dem Streifen | kleine Klicks und Körner, jeweils aus dem Papier an dieser Stelle gelesen |

Was klingt, ist die **Struktur**, nicht die Helligkeit: glatte Stellen sind leise und weich,
faserige Stellen reich und hell. Im **Gegenlicht** dreht sich das um: Das Papier wird gegen das
Licht gehalten, und die dünnen Stellen klingen statt der dichten Fasern.

## Spielen

- FASER ist polyphon (12 Stimmen). Alle Stimmen lesen dieselbe Stelle im Papier – ein Akkord
  hat also eine gemeinsame Klangfarbe, die sich mit dem Lesekopf verändert.
- **Druck:** Der Anschlag bestimmt den Druck auf das Papier: lauter, heller (Filter), schneller
  reibendes Rauschen, mehr Knistern. Wie stark, stellt **Anschlag** ein. **Aftertouch** und das
  **Modulationsrad** geben zusätzlich Druck, auch auf gehaltene Noten.
- Pitch-Bend ±2 Halbtöne, Haltepedal wird unterstützt.

## Das Papier (Mitte)

- **Klick ins Papier:** setzt den Lesekopf an diese Stelle. **Ziehen:** Du führst den Lesekopf
  selbst und „reibst“ mit der Maus über das Papier. Beim Loslassen fährt er von dort weiter.
- Die grüne Spur zeigt den Weg der letzten Minuten, der helle Strich am Kopf den Lesestreifen
  (so breit wie *Breite*). Knistern leuchtet dort kurz auf, wo es entsteht.
- **Lupe** (links unten): das Papier direkt unter dem Kopf, aus der Nähe.
- **Lesezeile** (rechts unten): die Bildzeile, die gerade zur Wellenform wird.

## Papier

- **Papier-Menü:** sechs handgeschöpfte Papiere, die FASER selbst erzeugt (nahtlos, der Kopf kann
  endlos fahren):
  - *Hadernbütten* – Baumwollhadern, wolkig, kurze Fasern, ein paar Einschlüsse
  - *Geripptes Bütten* – mit Rippen und Kettlinien der Schöpfform: periodisch, fast tonal
  - *Kozo (Japanpapier)* – lange, gerichtete Bastfasern, dünn, mit hellen Stellen (schön im Gegenlicht und mit *Faser folgen*)
  - *Blütenpapier* – mit eingepressten Blütenblättern, Halmen und Samen: viel Knistern
  - *Trockenmoos-Bütten* – mit eingeschöpften Moosbüscheln
  - *Löschkarton* – dick, flockig, rau: viel Rauschen

  Dazu sechs Tuschezeichnungen von Christoph Campregher – auch sie sind auf Papier und lassen sich lesen.
- **Scan laden** (PNG/JPG) oder ein Bild einfach aufs Papier ziehen: dein eigener Papierscan.
  Er wird im Projekt mitgespeichert (bis 1024 Pixel an der langen Seite). Tipp: hochauflösend
  scannen, ohne Schärfen und Kontrastverstärkung; FASER gleicht die Helligkeit selbst aus.
  Ein Scan mit Durchlicht (Papier auf einem Leuchttisch) klingt im Gegenlicht-Modus besonders schön.
- **fix:** Das Papier bleibt, wenn du Presets wechselst.
- **GEGENLICHT:** das Papier gegen das Licht – dünne Stellen klingen statt der dichten Fasern,
  und statt der Knoten knistern die dünnen Stellen.

## Lesepfad

- **Kurvenform:**
  - *gerade* – fährt in die eingestellte Richtung, wie ein Scannerbalken
  - *Welle* – schlängelt sich um die Richtung
  - *Spirale* – dreht sich von der Stelle, an der der Kopf steht, nach außen und wieder zurück;
    die ganze Spirale wandert dabei langsam in die eingestellte Richtung
  - *Zufallsweg* – weite, natürliche Bögen; zusammen mit *Faser folgen* ein Weg entlang der Fasern
- **Halt:** Der Kopf bleibt stehen. Rauschen und Knistern lesen weiter rund um die Stelle.
- **Richtung:** wohin der Kopf fährt (bei der Spirale: wohin sie wandert).
- **Tempo:** 0,4 bis 400 Pixel des Scans pro Sekunde. Langsam = die Klangfarbe wandert kaum,
  schnell = lebendiges Flackern.
- **Breite:** wie viel Papier quer zum Weg in eine Schwingung geht (2–200 px). Schmal = wenige
  Fasern über eine ganze Schwingung, weich und rund. Breit = viele Fasern pro Schwingung, hell und
  rau. Die Breite bestimmt auch, wie groß der Bereich ist, in dem Knistern und Rauschen lesen.
- **Faser folgen:** Der Weg biegt sich in die Richtung der Fasern, die FASER im Bild erkennt.
- **Weite:** Stereo. Links und rechts werden zwei benachbarte Zeilen gelesen; Knistern links
  oder rechts vom Weg erklingt links oder rechts.

## Quellen

Jede Quelle hat einen Pegel und einen Charakter-Regler daneben:

- **Wellen** + **Ton:** Ton bestimmt, wie deutlich die Tonhöhe hervortritt. Links das rohe Papier
  (viele Obertöne, rauer), rechts mehr Grundton, weicher und runder.
- **Rauschen** + **Farbe:** Farbe ist, wie schnell der Kritzel-Leser reibt: langsam = dunkles
  Rumpeln, schnell = helles Rauschen. Höhere Noten reiben etwas schneller.
- **Knistern** + **Dichte:** Dichte bestimmt, wie viele Fasern knistern: links nur die stärksten
  Knoten und Einschlüsse, rechts alle. Wie oft es knistert, hängt vom Papier an der Stelle ab:
  glatte Stellen bleiben still.

## Spielen (Hüllkurve)

**Attack, Decay, Sustain, Release**, **Anschlag** (wie sehr der Anschlag Druck bedeutet) und
**Gleiten** (Portamento von der zuletzt gespielten Note).

## Klang

- **Filter** und **Resonanz:** Tiefpass pro Stimme; Druck öffnet ihn, höhere Noten etwas mehr.
- **Körnung:** leichte Sättigung („Papierkörnung“), deren Stärke dem Papier unter dem Lesekopf folgt.
- **Raum** und **Hall:** Hallgröße und Hallanteil.
- **Pegel:** Ausgang. Ein sanfter Begrenzer verhindert Übersteuern.

## Presets

18 Presets „by trockenmoos“ in vier Gruppen: *Spielbar*, *Flächen*, *Texturen*,
*Knistern & Rauschen*. Die meisten bringen ihr eigenes Papier mit (mit **fix** behältst du deins).

## Im Projekt

FASER speichert mit dem Projekt alle Regler, das Papier (auch eigene Scans) und die Stelle,
an der der Lesekopf gerade steht.

Der Lesekopf fährt im Takt des Audios. Ein Bounce oder Freeze in der DAW klingt deshalb wie das
Abspielen – vorausgesetzt, der Kopf startet an derselben Stelle (er fährt weiter, solange das
Plugin läuft, auch ohne Noten).

## CPU

Etwa 1 % eines Kerns pro Stimme; alle 12 Stimmen mit breitem Streifen und vollem Knistern
etwa 15 %.

## Lizenz und Hinweis

Gratis-Plugin von trockenmoos. Konzept, Tuschezeichnungen, Klanggestaltung und Tests:
Christoph Campregher. Der Code wurde vollständig von Claude (Anthropic) nach seinem Konzept
geschrieben – eine offen deklarierte Zusammenarbeit mit KI.
