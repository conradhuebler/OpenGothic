# Ferne Lande

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt. Im laufenden Spiel noch nicht angesehen.

`[PATCHES] distantLands` (an; Menü *Mod-Optionen → Wasser*, beide Starter): Von Khorinis aus sind das Minental und
Jharkendar als Kulisse in der Ferne zu sehen, ohne Kollision, ohne Objekte, nicht begehbar.

## Wo sie liegen

Verschoben wird nur, nicht gedreht. Angaben in cm der Welt Khorinis.

| Nachbarwelt | Verschiebung x, y, z | Woher |
|---|---|---|
| Minental (`OLDWORLD`, `MODOLDWORLD`) | 23766, 3330, -88138 | gewählt, siehe unten |
| Jharkendar (`ADDONWORLD`) | 187500, 1500, 25000 | aus Odyssee übernommen |
| Jharkendar bei Odyssee (`MODADDONWORLD`) | 0, 0, 0 | die Welt liegt schon in Khorinis-Koordinaten |

- **Die Koordinaten der Spielwelten passen nicht zusammen.** Alle drei liegen um den Nullpunkt und überdecken sich.
- **Minental:** Die Welten teilen am Pass kein einziges Dreieck. Waagerecht sind die beiden Weltwechsel am Erzweg
  aufeinandergelegt; in Khorinis kommt man dort nach Norden schauend an, im Minental nach Süden, also ohne Drehung.
  Die Höhe folgt aus den Meeresspiegeln. Die wirkliche Länge des Passes ist damit auf null gesetzt.
- **Jharkendar:** `MODNEWWORLD` von Odyssee enthält rund 20 000 Dreiecke, die mit `ADDONWORLD` bei dieser Verschiebung
  auf den Zentimeter übereinstimmen, `MODADDONWORLD` rund 195 000. Die Stelle haben die Autoren von Odyssee gewählt;
  das Spiel selbst gibt keine an (nach Jharkendar führt ein magisches Portal). Für das Grundspiel gilt dieselbe.

## Wie

- Aus dem Weltnetz der Nachbarwelt entsteht ein Höhenfeld mit einem Punkt je 5 m und einer Farbe je Punkt (Mittel aus
  dem Kopf der Textur). Gebäude des Weltnetzes erscheinen nur grob, Objekte (Vobs) und damit Bäume gar nicht.
- Wo die aktuelle Welt selbst Land über dem Meer hat, entfällt es. An den Schnittkanten und an den Außenrändern der
  Nachbarwelt, wo die Berge keine Rückseite haben, sind Flanken mit 48 Grad bis zum Meer ergänzt.
- Gebaut wird in einem eigenen Thread beim ersten Bild, rund 0,3 s; danach liegt das Ergebnis unter
  `cache/backdrop-<Welt>-*.bin` (rund 2,5 MB) neben den Spielständen.
- Gezeichnet nach dem Himmel, vor Wasser und offenem Meer, mit eigenem Tiefenpuffer ohne ferne Ebene
  (`shader/backdrop/`). Sonne, Himmelslicht, Wolkenschatten, Dunst und Nebel wie beim Land der Welt, keine Schlagschatten,
  nicht im Raytracing.

## Grenzen

- Nur von Khorinis aus (`NEWWORLD`, `MODNEWWORLD`), nicht umgekehrt.
- Was die eigene Welt jenseits der Sichtweite abschneidet, bleibt abgeschnitten; dahinter ist die Kulisse zu sehen.
- Von der Stadt aus verdecken die Berge von Khorinis Jharkendar weitgehend.
- Am Pass steht man dicht vor einer ergänzten Flanke; dort sieht man, wie grob das Höhenfeld ist.

## Andere Welten einstellen

Eine Zeile je Welt, Einträge aus Dateiname und Verschiebung. `Gothic.ini` geht vor der `.ini` der Mod, diese vor dem
Eingebauten. Ein Eintrag mit unbekanntem Dateinamen (etwa `NONE`) schaltet die Kulisse dieser Welt ab.

```ini
; Gothic.ini
[BACKDROP]
NEWWORLD=OLDWORLD.ZEN 23766 3330 -88138 ADDONWORLD.ZEN 187500 1500 25000

; in der .ini einer Mod
[OPENGOTHIC_BACKDROP]
MYWORLD=MYVALLEY.ZEN 0 0 -90000
```

Die eingebauten Einträge gelten nur, wenn die Welt an Erzweg und Steinkreis Land hat: Eine Mod, die unter dem Namen
`NEWWORLD` eine eigene Welt mitbringt, bekommt keine.
