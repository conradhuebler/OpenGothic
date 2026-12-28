# Löcher in fernen Bergen 🤖

Die Berge am Rand einer Welt sind oft nur eine dünne Fläche mit einer sichtbaren Seite. Von hinten oder an ihrer Kante
vorbei sieht man Himmel, wo Fels sein sollte. Zwei Schalter, beide aus (Menü *Mod-Optionen → Landschaft → Fenster und Fels*,
Starter), wirken beim nächsten Laden eines Spielstands. Beides wird nur gezeichnet: keine Kollision, nicht in den
Strahlen des Raytracings.

**Stand: baut; im Spiel noch nicht gesehen, von keinem Menschen getestet.** Code: `common/graphics/rimmesh.cpp`.

## `[PATCHES] rimBackFaces` – Fels von hinten

Jedes Dreieck aus Naturfels oder -boden wird ein zweites Mal mit umgedrehter Vorderseite gezeichnet. Ausgenommen:
Innenräume und Portale des Levels, fast ebener Boden (dessen Rückseite sieht man nur von unter der Erde) und Flächen,
die schon beide Seiten haben.

## `[PATCHES] rimSlopes` – ergänzte Hänge

An Kanten, an denen nur ein Dreieck hängt, läuft eine zweiseitige Schürze nach unten und außen (höchstens 60 m tief),
mit der Textur des Nachbardreiecks. Eine Kante bekommt sie nur, wenn alles gilt: Naturfels, kein Wegpunkt im Umkreis
von 15 m (von oben gesehen, auch für den Fuß der Schürze), nichts darüber, 1,5 m außerhalb keine Fläche in ähnlicher
Höhe, mindestens 2 m über dem Wasserspiegel, Teil eines Kantenzugs von mindestens 40 m.

## Was als Naturfels gilt

Nur der Texturname entscheidet, weil die Materialgruppe „Stein“ auch Dächer und Mauern enthält: `NATURE`, `ROCK`,
`FELS`, `MOUNTAIN`, `SURFACE`, `CAVEWALL`, `CLIFF`, `KLIPPE`, `GEBIRG`, `SKAL`, nicht aber Namen mit `ROOF`, `DACH`,
`WINDOW`, `DOOR`, `PFLASTER`, `MAUER`, `STONEWALL`, `SEABO`, `SEEBO`. Mods, die ihren Fels anders nennen, bekommen
nichts.

## Grenzen

- Ein Loch, hinter dem gar kein Fels modelliert ist, füllen die Rückseiten nicht.
- Die Schürzen sind glatte Schrägen ohne eigene Form und ersetzen keinen modellierten Berg. Sie setzen nur an wenigen
  Kanten an (Velaya: rund 150). Lücken an anderen Kanten bleiben.
- Die Zusatzflächen werfen Sonnenschatten.
- Steht die Kamera in oder hinter einem Felsen (Durchdringen), sieht sie jetzt dessen Rückseite statt hindurch.
- Eine Welt ohne Wegnetz bekommt keine Hänge.

## Umfang

Gezählt mit dem Modul allein an den Weltnetzen (ohne Spiel):

| Welt | Dreiecke der Welt | Rückseiten | Hänge |
|---|---|---|---|
| Velaya | 480 000 | +91 000 | 1 216 |
| Khorinis (`NEWWORLD`) | 436 000 | +91 000 | 1 368 |
| Minental (`OLDWORLD`) | 88 000 | +29 000 | 928 |
| Jharkendar (`ADDONWORLD`) | 332 000 | +61 000 | 136 |

Die Berechnung beim Laden kostet auf dem Entwicklungsrechner je Schalter rund 0,1 bis 0,2 s. Die Bildrate ist nicht
gemessen.

Am 26.12. vom Nutzer im Spiel gesehen, vom Leuchtturm aus mit beiden Schaltern: „sieht gut aus“.
