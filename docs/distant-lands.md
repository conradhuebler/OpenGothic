# Ferne Lande

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt. Im laufenden Spiel noch nicht angesehen.

`[PATCHES] distantLands` (an; Menü *Mod-Optionen → Wasser*, beide Starter): Khorinis, das Minental und Jharkendar sind
voneinander aus als Kulisse in der Ferne zu sehen, ohne Kollision, ohne Objekte, nicht begehbar. Das gilt für das
Grundspiel und für die `MOD*`-Welten von Odyssee.

## Wo sie liegen

Angaben von Khorinis aus gesehen, in cm; die Sicht von den anderen Welten aus rechnet die Engine daraus
(`BackdropMesh::ofGame`). Der Winkel dreht die Nachbarwelt um die Senkrechte durch ihren Nullpunkt, von oben gesehen
(Norden oben) gegen den Uhrzeigersinn; danach wird verschoben.

| Welt | Verschiebung x, y, z | Winkel | Woher |
|---|---|---|---|
| Minental (`OLDWORLD`, `MODOLDWORLD`) | 34882, 3330, -88499 | 15 | gewählt, siehe unten |
| Jharkendar (`ADDONWORLD`) | 187500, 1500, 25000 | 0 | aus Odyssee übernommen |
| Jharkendar bei Odyssee (`MODADDONWORLD`) | 0, 0, 0 | 0 | die Welt liegt schon in Khorinis-Koordinaten |

- **Die Koordinaten der Spielwelten passen nicht zusammen.** Alle drei liegen um den Nullpunkt und überdecken sich.
- **Minental, Lage:** Die Welten teilen am Pass kein einziges Dreieck. Die beiden Weltwechsel am Erzweg liegen
  aufeinander, die Höhe folgt aus den Meeresspiegeln. Die wirkliche Länge des Passes ist damit auf null gesetzt.
- **Minental, Winkel: unsicher.** Die Blickrichtung bei der Ankunft auf beiden Seiten ergibt 8 Grad nach links, die
  gewundenen Passwege je nach Länge zwischen 48 Grad nach rechts und 16 nach links (auf den langen Stücken 0 bis 12
  nach links). Die Ränder beider Karten verzahnen sich bei keinem Winkel. Ab etwa 15 Grad erscheint hinter dem Pass
  offenes Wasser. 15 Grad folgt dem Eindruck eines Spielers, dass es weiter nach links gehört, so weit das ohne Löcher
  geht.
- **Jharkendar:** `MODNEWWORLD` von Odyssee enthält rund 20 000 Dreiecke, die mit `ADDONWORLD` bei dieser Verschiebung
  auf den Zentimeter übereinstimmen, `MODADDONWORLD` rund 195 000. Die Stelle haben die Autoren von Odyssee gewählt;
  das Spiel selbst gibt keine an (nach Jharkendar führt ein magisches Portal). Für das Grundspiel gilt dieselbe.

### Anderen Winkel probieren

In der `Gothic.ini`, danach den Spielstand neu laden. Die Zeile ersetzt alle eingebauten Nachbarn der Welt, deshalb
steht Jharkendar mit darin (bei Odyssee `MODNEWWORLD=MODOLDWORLD.ZEN ... MODADDONWORLD.ZEN 0 0 0`):

```ini
[BACKDROP]
; 0 Grad
NEWWORLD=OLDWORLD.ZEN 23766 3330 -88138 0 ADDONWORLD.ZEN 187500 1500 25000
; 8 Grad:  OLDWORLD.ZEN 29684 3330 -88693 8
; 25 Grad: OLDWORLD.ZEN 42180 3330 -87128 25
; 30 Grad: OLDWORLD.ZEN 45712 3330 -85971 30
```

Das gilt nur von Khorinis aus; vom Minental und von Jharkendar aus bleibt der eingebaute Winkel.

## Wie

- Aus den Weltnetzen der Nachbarwelten entsteht ein gemeinsames Höhenfeld mit einem Punkt je 5 m und einer Farbe je
  Punkt (Mittel aus dem Kopf der Textur). Gebäude des Weltnetzes erscheinen nur grob, Objekte (Vobs) und damit Bäume
  gar nicht.
- Wo die aktuelle Welt selbst Land über dem Meer hat, entfällt es. Wo die Nachbarwelt dort abgeschnitten ist, steigt sie
  vom Rand des eigenen Landes an, damit der Pass nicht ins Meer abbricht; wo ihr Netz selbst aufhört, fällt sie mit 48
  Grad zum Meer.
- Gebaut wird in einem eigenen Thread beim ersten Bild, unter 0,5 s; danach liegt das Ergebnis unter
  `cache/backdrop-<Welt>-*.bin` (2 bis 3 MB) neben den Spielständen.
- Gezeichnet nach dem Himmel, vor Wasser und offenem Meer, mit eigenem Tiefenpuffer ohne ferne Ebene
  (`shader/backdrop/`). Sonne, Himmelslicht, Wolkenschatten, Dunst und Nebel wie beim Land der Welt, keine Schlagschatten,
  nicht im Raytracing.

## Grenzen

- Was die eigene Welt jenseits der Sichtweite abschneidet, bleibt abgeschnitten; dahinter ist die Kulisse zu sehen.
- Von der Stadt aus verdecken die Berge von Khorinis Jharkendar weitgehend.
- Am Pass steht man dicht vor einer ergänzten Flanke; dort sieht man, wie grob das Höhenfeld ist.

## Andere Welten einstellen

Eine Zeile je Welt, Einträge aus Dateiname, Verschiebung und wahlweise Winkel. `Gothic.ini` geht vor der `.ini` der Mod, diese vor dem
Eingebauten. Ein Eintrag mit unbekanntem Dateinamen (etwa `NONE`) schaltet die Kulisse dieser Welt ab.

```ini
; Gothic.ini
[BACKDROP]
NEWWORLD=OLDWORLD.ZEN 23766 3330 -88138 ADDONWORLD.ZEN 187500 1500 25000

; in der .ini einer Mod
[OPENGOTHIC_BACKDROP]
MYWORLD=MYVALLEY.ZEN 0 0 -90000
```

Die eingebauten Einträge gelten nur, wenn die Welt an zwei bekannten Stellen Land hat: Eine Mod, die unter einem Namen
des Spiels eine eigene Welt mitbringt, bekommt keine.
