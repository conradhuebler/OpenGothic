# Ferne Lande

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt. Im laufenden Spiel noch nicht angesehen.

`[PATCHES] distantLands` (an; Menü *Mod-Optionen → Landschaft → Ferne Lande*, beide Starter): Khorinis, das Minental und Jharkendar sind
voneinander aus als Kulisse in der Ferne zu sehen, ohne Kollision, nicht begehbar. Das gilt für das Grundspiel und für
die `MOD*`-Welten von Odyssee.

`[PATCHES] distantLandsDetail` (1; 0 niedrig, 1 hoch): **hoch** ist ein Höhenfeld mit einem Punkt je 2,5 m und Bäumen
darauf, **niedrig** eines mit einem Punkt je 5 m ohne Bäume. Beide tragen die Texturen der Materialien.

Auch ohne Nachbarn gilt das Verfahren für **jede Außenwelt**: Was die eigene Welt jenseits der Sichtweite abschneidet,
wird als grobe Silhouette ergänzt, die in den Dunst übergeht. Vorher schien dort das offene Meer durch. Das läuft,
solange `farView` oder `openSea` an ist.

## Was man nicht sehen soll

Die Kulisse ist nur Bild: Sie ändert weder, was NPCs wahrnehmen, noch Tagesabläufe, Figuren oder Skripte. Aus der Ferne
ist nur die Gestalt eines Landes zu sehen, nicht, was in ihm geschieht:

- Von Nachbarwelten keine Lager, Gebäude, Feuer, Zelte oder Verzierungen (nach Texturnamen; von den Objekten nur Bäume).
- Schnee nur in den oberen 30 % des höchsten Schneebergs, darunter gewöhnlicher Fels. Die Horte der Drachen (Vulkan,
  Stein, Sumpf) sehen aus wie der übrige Fels.
- Das eigene Land jenseits der Sichtweite ist ein Höhenfeld: nur die Außenhaut, keine Höhleneingänge.
- **Aus der Hafenstadt von Khorinis** ist gar kein fernes Nachbarland zu sehen: Dort liegt offenes Meer. Voll
  ausgeblendet bis 30 m über dem Meer im Umkreis von 220 m um (-4000, -18000), dazwischen weich bis 50 m und 320 m.

Die Auswahl geht nach Namen und kann in Mods etwas durchlassen oder zu viel weglassen.

## Wo sie liegen

Die Angaben dieses Abschnitts stehen seit dem 29.12.2026 nicht mehr im Quelltext, sondern in Textdateien
(`scripts/farlands/*.farlands`, in die Engine eingebaut). Aufbau, Vorrang und wie eine weitere Mod einen Eintrag
bekommt: [welteditor.md](welteditor.md), „Die Datei der fernen Lande“. Dort steht auch, wie man Stücke der fernen
Lande und des eigenen Geländes von Hand entfernt. `BackdropMesh::ofGame` liest daraus.

Angaben von Khorinis aus gesehen, in cm; die Sicht von den anderen Welten aus rechnet die Engine daraus
(`BackdropMesh::ofGame`). Der Winkel dreht die Nachbarwelt um die Senkrechte durch ihren Nullpunkt, von oben gesehen
(Norden oben) gegen den Uhrzeigersinn; danach wird verschoben.

| Welt | Verschiebung x, y, z | Winkel | Woher |
|---|---|---|---|
| Minental (`OLDWORLD`, `MODOLDWORLD`) | 34882, 3330, -88499 | 15 | gewählt, siehe unten |
| Jharkendar (`ADDONWORLD`) | 92938, 1424, 97148 | 0 | Nordosten, nach den Dialogen des Spiels |
| Jharkendar bei Odyssee (`MODADDONWORLD`) | 0, 0, 0 | 0 | die Welt liegt schon in Khorinis-Koordinaten |

- **Die Koordinaten der Spielwelten passen nicht zusammen.** Alle drei liegen um den Nullpunkt und überdecken sich.
- **Minental, Lage:** Die Welten teilen am Pass kein einziges Dreieck. Die beiden Weltwechsel am Erzweg liegen
  aufeinander, die Höhe folgt aus den Meeresspiegeln. Die wirkliche Länge des Passes ist damit auf null gesetzt.
- **Minental, Winkel: unsicher.** Die Blickrichtung bei der Ankunft auf beiden Seiten ergibt 8 Grad nach links, die
  gewundenen Passwege je nach Länge zwischen 48 Grad nach rechts und 16 nach links (auf den langen Stücken 0 bis 12
  nach links). Die Ränder beider Karten verzahnen sich bei keinem Winkel. Ab etwa 15 Grad erscheint hinter dem Pass
  offenes Wasser. 15 Grad folgt dem Eindruck eines Spielers, dass es weiter nach links gehört, so weit das ohne Löcher
  geht.
- **Jharkendar, Grundspiel:** Die Dialoge legen es „hinter die Berge im Nordosten“ von Khorinis. Gewählt wie im
  Versuch „eine Welt“: nicht gedreht, Piratenküste zum offenen Meer, ohne Überdeckung des Landes von Khorinis.
- **Jharkendar bei Odyssee:** `MODADDONWORLD` liegt schon in Khorinis-Koordinaten (0, 0, 0), wie die Autoren es gebaut
  haben. Beide Spiele haben eigene Einträge; `[BACKDROP]` überschreibt sie.

### L'Hiver Edition (Spine 201)

Status: 🤖 KI-geschrieben. Ohne Spiel geprüft (`tests/lhiverfar`, Draufsichten der Engine und des Werkzeugs).
Der erste Stand (ohne Abstand zu den Wegen) wurde vom Spieler im Spiel gesehen und bemängelt. **Der jetzige Stand ist im Spiel noch nicht
angesehen und von keinem Menschen getestet.**

L'Hiver behält die Namen der Welten des Spiels, hat aber Land ergänzt: Khorinis reicht hinter dem Erzweg 260 m weiter
nach Süden bis an ein Meer mit Inseln (im Folgenden die Landzunge), das Minental hat im Nordwesten eine Küste mit
Inseln bekommen, und ein dritter Weltwechsel (der Küstenweg, `NW_3_OW_ORETRAIL` / `OW_3_NW_ORETRAIL`) verbindet beide
auf Meereshöhe. Für L'Hiver gelten deshalb eigene Lagen, ohne dass etwas einzustellen ist:

| Welt | Verschiebung x, y, z | Winkel | Woher |
|---|---|---|---|
| Minental | 42650, 3361, -74610 | 29 | gewichtete Anpassung an die drei Weltwechsel, siehe unten |
| Jharkendar | 91419, 1484, 95058 | 0 | Nordosten, nicht gedreht, an Khorinis herangerückt, bis die Ränder sich treffen |

Vorgabe des Spielers: Die Länder liegen aneinander, ohne Meerenge dazwischen; der Küstenweg zählt am wenigsten; wo
zwei Länder denselben Boden beanspruchen, gewinnt eines und das andere wird dort ausgeblendet.

- **Erkennung:** an Boden, den nur L'Hiver hat (je Welt eine Stelle mit Höhe, auf 3 m genau): Khorinis
  (29059, 116, -57681), Minental (-30103, -2321, 34428), Jharkendar (-28121, -1543, 23623). Das Grundspiel, Odyssee
  und Velaya haben dort keinen Boden auf dieser Höhe und behalten ihre Lagen und Regeln. Im Log steht dann
  `distant lands: NEWWORLD is the one of L'Hiver Edition`.
- **Minental, Winkel 29 Grad:** das gewichtete Mittel der Winkel, die die Gehrichtungen an den drei Weltwechseln
  ergeben (Erzweg 19 Grad, Mine 38 Grad, Küstenweg 196 Grad; Gewichte 1, 1 und 0,1).
- **Minental, Verschiebung:** bei diesem Winkel die Lage, bei der die gewichtete Summe der Abstandsquadrate der drei
  Punktepaare am kleinsten ist (gleiche Gewichte). Die Enden liegen dann auseinander: Erzweg 119 m, Mine 153 m,
  Küstenweg 497 m. Am Erzweg und an der Mine ändert der Winkel daran zwischen 0 und 45 Grad kaum etwas (114 bis 119 m
  und 147 bis 155 m): In Khorinis liegt die Mine 108 m nördlich des Erzwegs, im Minental 162 m südlich davon. Die
  Wechsel sind die Enden von Wegen unbekannter Länge, nicht dieselben Orte.
- **Die Abstände allein legen den Winkel nicht fest.** Ohne die Gehrichtungen fällt der Rest stetig bis 160 Grad
  (Erzweg 60 m, Mine 42 m); dann läge das Minental verkehrt herum auf Khorinis (73 ha aufeinander).
- **Überdeckung:** 16 ha Land liegen aufeinander (je 16 % beider Länder): die Landzunge von Khorinis mit dem Erzweg
  steckt im Norden des Minentals.
- **Jharkendar:** von der alten Lage 72 m auf das Portal von Khorinis zu geschoben. Die Ränder treffen sich (0,09 ha
  aufeinander), und kein Weg Jharkendars kommt näher als 10 m an Land von Khorinis.
- Gerechnet mit `eine-welt/werkzeug/lhiver_fuge.py`, Draufsichten je Standort mit `lhiver_sicht.py`.
- Die Dracheninsel wird wie im Grundspiel von nirgends gezeigt.

**Wer gewinnt, wo zwei Länder denselben Boden haben** (nur bei L'Hiver; sonst gilt weiter: der höhere Punkt):

| Gesehen von | Regel | Ausgeblendet |
|---|---|---|
| Khorinis | Khorinis ist die Welt selbst und bleibt ganz. Das Minental endet an ihrem Land, in zwei Kreisen offener See und im Abstand zu ihren Wegen. | Minental: 48 ha von 102 ha (47 %, Stand mit drei Kreisen; ohne den Kreis vor den Kais nicht neu gezählt), Jharkendar 2 ha |
| Minental | Das Minental ist die Welt selbst und bleibt ganz. Khorinis endet an ihrem Land und im Abstand zu ihren Wegen. | Khorinis: 30 ha von 103 ha (29 %), Jharkendar 0,1 ha |
| Jharkendar | Jharkendar bleibt ganz. Zwischen den beiden Nachbarn behält das Minental den Boden, weil es das geschlossenere Land ist (98 % in einem Stück; Khorinis 95 %, mit Inseln und Landzunge). | Khorinis: 22 ha (die Landzunge und die Ecke vor Jharkendars Wegen), Minental nichts |

- Die Welt, in der man steht, kann nicht verlieren: Sie ist das begehbare Level. Deshalb sieht man von Khorinis aus
  die Landzunge und vom Minental aus dessen Norden an derselben Stelle. Das widerspricht sich und ist so gewollt.
- **Zwei Kreise offener See vor Khorinis** (`SeaLHiver`, in cm von Khorinis, x, z, Radius): um die Landzunge mit
  ihrem Meer und ihren Inseln (20000, -64000, 24000), wo der Küstenweg auf Meereshöhe läuft; am Fuß der Klippen
  zwischen ihr und dem Hafen (4000, -37000, 16000). Ohne sie stünde das Minental auf dem Wasser, das L'Hiver dort
  gebaut hat, und über elf Wegpunkten, die meisten am Küstenweg.
- **Der Kreis vor den Kais ist entfallen** (28.12.2026, vom Spieler entschieden; vorher 220 m um (-14000, -56000) wie
  im Grundspiel). Er blendete die ganze Nordwestküste des Minentals mit ihren Inseln aus, die bei dieser Platzierung
  350 m südlich der Kais liegt und zu der man hinüberschwimmt ([crossing.md](crossing.md), „Schwimmweg“). Der Spieler
  stand dort im offenen Meer und vermisste die Küste (Spielstand „hier muesste etwas das miniental mit der kueste
  sein“). Vom Hafen aus sieht man jetzt hinter der Landspitze mit dem Turm die Küste des Minentals. Im Spiel von der KI
  nur aus dem Wasser südlich des Hafens angesehen (ein Bild, Sperre an), nicht von den Kais.
- **Abstand zum begehbaren Gebiet** (`Bay::keepOff`, nur L'Hiver): Kein Nachbar steht näher als 250 m an einem
  Wegpunkt der Welt, in der man steht, und näher als 100 m an ihrem Land (Inseln und Ufer haben keine Wegpunkte).
  Dahinter steigt die Kulisse mit einer Neigung von 0,45 (24 Grad) aus dem Meer, ohne Wand. Anlass: Im Spiel stand
  die Kulisse am Küstenweg als Wand im Wasser neben dem begehbaren Fels und hing als dünne Schale darüber (Fotos des
  Spielers vom 27.12.2026). Geprüft ohne Spiel: der nächste Punkt einer Kulisse über dem Meer liegt in allen drei
  Welten 230 m vom nächsten Wegpunkt (der Abstand wird auf dem Raster gemessen und fällt bis 8 % zu kurz aus).
- **Dadurch liegt wieder Wasser zwischen den Ländern**, überall wo Wege oder Land der eigenen Welt nah sind: ein Ring
  von 100 bis 250 m. Die Vorgabe „kein Wasser dazwischen“ gilt nur noch für die Lage der Länder, nicht für das, was
  man aus der Nähe sieht. Der Spieler hat entschieden, dass der Abstand vorgeht.
- **Nahes Nachbarland als Sperre** ersetzt diesen Abstand, wenn es eingeschaltet ist: siehe den nächsten Abschnitt.
- Kein Wegpunkt einer der drei Welten liegt unter einer Kulisse.
- Aufgefüllt wurde nichts.

### Nahes Nachbarland als Sperre

Status: 🤖 KI-geschrieben. ⚙️ Die Wand ist ohne Spiel gegen alle Wege geprüft (`tests/barrier`). Im Spiel von der KI in
geskripteten Läufen angesehen (L'Hiver, alle drei Welten geladen; Bilder nur aus Khorinis beurteilt). Dabei treffen
Strahlen und Kugeln, wie das Spiel sie wirft, die Wand an jeder geprüften Stelle von beiden Seiten (`OG_BARRIER_TEST`:
618 von 618 in Khorinis, 290 von 290 im Minental, 126 von 126 in Jharkendar). Mit der Spielfigur dagegen geschwommen
ist niemand.
**Von keinem Menschen getestet.**

`[PATCHES] distantLandsBarrier` (0, aus; Menü *Mod-Optionen → Landschaft → Ferne Lande*, beide Starter). Wunsch des
Spielers: nahes Nachbarland soll man ordentlich sehen, aber nicht betreten können. Es wirkt nur, wo Länder ineinander
liegen (`Bay::keepOff`, also bei L'Hiver), und nur zusammen mit `distantLands`, `farView` und einem offenen Meer.

**Was man sieht.** Im Umkreis von 300 m hinter seinem Fuß steht das Nachbarland selbst da: seine echten Dreiecke mit
ihren Materialien und seine Bäume, gezeichnet wie ein Objekt der Welt (Licht, Schatten, Dunst). Dahinter
übernimmt die Kulisse; beide überdecken sich 30 m.

- **Zum Spieler hin endet es in einer Felsklippe**, die aus dem Meer steigt (Neigung im Mittel 1,6, also 58 Grad, mit
  Buckeln bis 11 m). Über der Klippe ist das Land abgeschnitten.
- **Fels in der Farbe der eigenen Welt:** Klippe, Körper und die Felsflächen des Nachbarn tragen das Felsmaterial
  der Welt, in der man steht (siehe unten, „Gebirge verbunden“).
- **Darunter liegt ein geschlossener Körper** (Höhenfeld, ein Punkt je 2,5 m, knapp unter der Oberfläche). Wo dem
  Nachbarn Flächen fehlen, weil er sie nie von außen gezeigt hat (die Rückseiten seiner Randberge), sieht man diesen
  Körper, an Steilstellen als Fels. Einseitige Schalen in der Luft gibt es dadurch nicht.
- **Nicht gezeigt** wie bei der Kulisse: Lager, Gebäude und alle Objekte außer Bäumen; ebenso Höhlen und Unterseiten
  von Überhängen (alles, was mehr als 3 m unter dem tiefsten Land im Umkreis von 7,5 m liegt). Seen und Flüsse des
  Nachbarn bleiben, sein Meer nicht.

**Wo man anhält.** Vor dem Land steht im Wasser eine unsichtbare Wand, 6 m vor der Uferlinie der Klippe, von 60 m
unter dem Meer bis 30 m über dem höchsten Punkt. Das Land selbst hat keine Kollision: Man kommt nicht hinauf und kann
nirgends hängen bleiben. Die Wand ist ein statischer Körper wie der eines Objekts; nichts davon steht im Spielstand.

**Abstände** (`BarrierMesh`): Der Fuß der Klippe hält 40 m von allen Wegen (Wegpunkte und alle 5 m ihrer
Verbindungen) und 30 m von Land der Welt, auch von Inseln und Ufern ohne Wege, **soweit dieses Land näher als 100 m an
einem Weg liegt**; bis 150 m läuft der Abstand auf null aus (`FarWays`, `FarFade`). Weiter draußen ist das Land der Welt
die Rückseite ihrer Randberge, und das Sperrland schließt daran an. Wasser zwischen zwei Stücken der
Welt, das schmaler als 300 m ist (Küste und vorgelagerte Insel, Buchten), bleibt ganz frei. Die Kreise
offener See von L'Hiver entfallen, solange die Sperre an ist.

Geprüft ohne Spiel (`tests/barrier`, alle drei Welten von L'Hiver; schlägt fehl, wenn die Wand näher als 30 m an
einem Weg oder 20 m an Land der Welt steht, dahinter ein Weg oder Land liegt oder sie eine Lücke hat):

| Welt | Sperrland | nächster Weg zur Wand | nächstes eigenes Land in Wegnähe (bis 70 m) zur Wand | Wege oder Land hinter der Wand |
|---|---|---|---|---|
| Khorinis | Minental im Süden und Südwesten, Jharkendar im Nordosten | 39 m | 30 m | keine |
| Minental | Khorinis im Nordosten | 63 m | 29 m | keine |
| Jharkendar | Khorinis im Süden | 60 m | 29 m | keine |

- **Kein Kanal mehr hinter den Randbergen** (28.12.2026). Anlass: zwei Spielstände des Spielers, in denen der Held
  im offenen Meer hinter den Randbergen schwamm (Khorinis bei 53536, -62976, östlich der Landzunge; Minental bei
  -5490, 53448, nördlich des Passes), 13 und 18 m vom Land der Welt, 168 und 169 m vom nächsten Weg. Dort lag ein
  Streifen von 30 m Wasser zwischen den Rückseiten der Berge, die von hinten keine Flächen haben, und der Klippe des
  Sperrlands; man sah durch die Welt. Jetzt liegt die erste Stelle 18 m hinter dem Fuß der Klippe, die zweite an
  ihrem Fuß (`tests/barrier` mit `BARRIER_AT`). Im Spiel hat die KI die Kamera an beide Stellen gesetzt
  (`tests/lhiverfar/khorinis2.txt`, `minental2.txt`): Die erste liegt jetzt im Inneren des Sperrlands, an der zweiten
  steht die Klippe; westlich davon bleibt ein Spalt von wenigen Metern, in dem die Wand steht. Hingeschwommen ist
  niemand. Wie der Held dorthin kam, ist nicht bekannt.
- **Gebirge verbunden, Fels der eigenen Welt** (28.12.2026). Anlass: Spielstand des Spielers „hier gebirge
  verbinden“ (Khorinis bei 46851, -71810, im Wasser hinter den Bergen östlich der Landzunge, 109 m vom nächsten Weg).
  Dort lag ein Kanal von 25 m zwischen dunklem Fels von Khorinis und der helleren, olivfarbenen Klippe des Minentals.
  - *Verbinden:* Eine **Klippe der eigenen Welt** (Land, das im Umkreis von 7,5 m mindestens 15 m über das Meer
    steigt) gilt schon ab 90 m von den Wegen als Rückseite der Randberge (`CliffWays`; bis 60 m voller Abstand,
    dazwischen läuft er aus). Dort hält das Sperrland keinen Abstand mehr, sondern greift 25 m in den Fels der Welt
    hinein (`RimIn`), sodass an der Naht kein Wasser und kein Spalt unter Meereshöhe bleibt. Flaches Land (Strände,
    Inseln) behält den Abstand wie bisher bis 100 m, auslaufend bis 150 m.
  - *Farbe:* Klippe, Körper und alle Felsflächen des Nachbarn im Sperrland (jedes Material, von dem mehr als die
    Hälfte der Fläche steil ist) tragen jetzt **das Felsmaterial der eigenen Welt**: das häufigste an ihren
    Steilflächen, die dem Sperrland zugewandt sind (bis 50 m vor dessen Fuß). Die Texturgröße wird angeglichen (cm
    Land je Texturlänge des Materials in der eigenen Welt). In Khorinis ist das `NW_NATURE_STEIN_01`, im Minental
    `OW_SURFACE_MOUNTAIN_01`, in Jharkendar `NW_SEQ_MOUNTAIN_03_XL` (`tests/barrier` nennt es). Gras, Wege, Schnee,
    Sand und Wasser des Nachbarn bleiben. Die ferne Kulisse hinter den 300 m ist unverändert.
  - *Geprüft:* `tests/barrier` für alle drei Welten bestanden; die Stelle des Spielstands liegt jetzt 29 m hinter dem
    Fuß. Von der KI im Spiel in Khorinis angesehen (`tests/lhiverfar/gebirge.txt`, aus dem Wasser westlich der Stelle
    und von oben): Der Kanal endet, wo beide Felsen zusammenstoßen, beide im selben Stein. Am oberen Rand der Naht
    bleibt eine Kerbe, durch die man Himmel sieht; die Klippe zeigt weiter die gestreckte Textur. Minental und
    Jharkendar nicht angesehen.
  - *Folgen:* Der Spielstand selbst liegt jetzt im Inneren des Sperrlands (ohne Kollision; von dort sieht man es von
    innen). Der Test „Wand nicht näher als 20 m an Land der Welt“ gilt nur noch für Land, das vollen Abstand bekommt
    (`BarrierMesh::standsOff`); der nächste Wert in Khorinis ist 25 m (vorher 30 m), der nächste Weg 39 m.
- **Nicht gelöst:** Das offene Meer trägt den Schwimmer überall weiter, auch wo die Welt kein eigenes Wasser hat. Wo
  kein Sperrland steht, kommt man weiter hinter die Randberge. Das zu schließen hieße, das Schwimmen im offenen Meer
  an einer Linie um die Welt enden zu lassen.
- **Folge für das Bild:** Zwischen der Welt und dem Nachbarn liegt weiter Wasser, jetzt ein Streifen von 40 bis etwa
  100 m statt 100 bis 250 m. Wo das eigene Land unbegehbarer Fels ist, liegt der Streifen trotzdem dazwischen.
- **Grenzen:** Die Wand steht nur vor dem Sperrland. Wer es weiträumig umschwimmt, kommt wie bisher ohne Halt in die
  Kulisse dahinter. Pfeile und Zauber enden an der Wand, die Kamera auch. NPCs kennen dort keine Wege.
- **Kosten:** in Khorinis 88 000 Dreiecke des Nachbarn, 155 000 des Körpers und 1 700 Bäume; das Bauen verlängert das
  Laden um etwa eine Sekunde (einmal gemessen: 1,6 s statt 0,3 bis 1 s für die fernen Lande). Bildrate nicht gemessen.
- **Die Klippe sieht aus der Nähe noch gemacht aus:** eine gleichmäßig steile Felswand, deren Textur von oben
  aufgelegt und bis zum Doppelten gestreckt ist; ihre Kacheln sind zu erkennen. Deshalb ist der Schalter aus.
- **Nicht beurteilt:** die Bilder aus dem Minental (dort lag das Sperrland als dunkle Fläche im Dunst) und aus
  Jharkendar (Kamera stand in einer Gruft). Umschalten im laufenden Spiel ist gebaut, aber nicht ausprobiert.
- **Zweites Landschaftsnetz geht nicht:** Der Renderer zeichnet alle Landschaft aus den Puffern eines einzigen
  Netzes; ein zweites zeigte Stücke der Welt mit den Texturen des Nachbarn (rotes und weißes Meer). Das Sperrland ist
  darum ein statisches Objekt.
- Mit dem Übergang in die Nachbarwelt (anderer Zweig) hat das nichts zu tun: Die Sperre kennt nur Bild und Wand.

### Anderen Winkel probieren

In der `Gothic.ini`, danach den Spielstand neu laden. Die Zeile ersetzt alle eingebauten Nachbarn der Welt, deshalb
steht Jharkendar mit darin (bei Odyssee `MODNEWWORLD=MODOLDWORLD.ZEN ... MODADDONWORLD.ZEN 0 0 0`):

```ini
[BACKDROP]
; 0 Grad
NEWWORLD=OLDWORLD.ZEN 23766 3330 -88138 0 ADDONWORLD.ZEN 92938 1424 97148
; 8 Grad:  OLDWORLD.ZEN 29684 3330 -88693 8
; 25 Grad: OLDWORLD.ZEN 42180 3330 -87128 25
; 30 Grad: OLDWORLD.ZEN 45712 3330 -85971 30
```

Das gilt nur von Khorinis aus; vom Minental und von Jharkendar aus bleibt der eingebaute Winkel.

## Wie

- Aus den Weltnetzen entsteht ein Höhenfeld: je Punkt die höchste Stelle des Landes und deren Textur. Es ist von jeder
  Seite geschlossen: An offenen Rändern gehen Wände bis unter das Meer, Löcher (wo Lager fehlen) werden von ihren
  Rändern her geschlossen. Überhänge, Höhlen und senkrechte Wände gibt es darin nicht; Felswände sind steile Hänge.
- Die Weltnetze der Nachbarn selbst werden **nicht** gezeichnet: Sie sind einseitige Schalen ohne Rückseiten und hingen
  aus der Nähe und von oben als Scherben in der Luft.
- Gebaut wird in einem eigenen Thread beim ersten Bild (0,3 bis 1 s); Texturen kommen danach, wenige je Bild. Kein
  Zwischenspeicher auf der Platte.
- Alle Materialien liegen in einem Texturfeld (Tempest `DescriptorArray`); ohne diese Fähigkeit des Geräts wird mit
  der mittleren Farbe je Material gezeichnet.
- Wo die aktuelle Welt selbst Land über dem Meer hat, endet das Feld der Nachbarn; es steigt von der Höhe des eigenen
  Landes an, und eine Punktreihe liegt darunter. Unsichtbare Wände (`FULLALPHA`) zählen nicht als Land.
- Gezeichnet nach dem Himmel, vor Wasser und offenem Meer, mit eigenem Tiefenpuffer ohne ferne Ebene
  (`shader/backdrop/`). Sonne, Himmelslicht, Wolkenschatten, keine Schlagschatten, nicht im Raytracing. Damit ein fernes
  Land nicht wie Ton aussieht: Grate heller, Senken dunkler und grüner, Fels an Steilhängen, Bewuchs in Flecken, die
  Textur in zwei Größen ohne sichtbare Kachel.
- **Kosten** (RTX 5070 Ti, außerhalb des Spiels gemessen): hoch etwa 0,2 bis 0,3 ms je Bild, niedrig etwa 0,1 bis
  0,2 ms. 0,7 bis 1,4 Mio. Dreiecke in hoch. Texturspeicher nicht gemessen.
- **Prüfung:** `BackdropMesh::hanging` zählt offene Kanten in der Luft; in allen sechs Welten und beiden Stufen 0.
- **Kein Kamm an fernen Felswänden** (vom Spieler von Velaya aus Richtung Jharkendar gesehen: Zähne an der Wasserlinie
  und senkrechte Streifen). Ursache: Die Textur eines Dreiecks ist die seiner ersten Ecke, an einer Wand trug jedes
  zweite Dreieck die Textur des Fußes. Jetzt ist die erste Ecke immer die höchste. Die Normalen an Steilstellen werden
  über 7 Punkte genommen und die Randwände nach ihren Nachbarn gemittelt, damit die Treppe des Höhenfelds nicht in
  Streifen beleuchtet wird; Felswände bekommen Schichten und Rinnen. Von der KI im Spiel von Velaya aus angesehen
  (andere Stelle der Küste als auf dem Foto des Spielers, dessen Spielstand lag schon woanders), kein Kamm mehr.

**Hafen von Khorinis:** Südlich der Kais bleibt im Umkreis von 220 m offene See: Dort stand der Westkamm des Minentals
unglaubwürdig nah. Die ferneren Berge sind vom Hafen aus zu sehen (außerhalb des Spiels gerendert).

## Fernsicht

Wie weit Ersatzland, eigenes wie Nachbarn, jenseits der Sichtweite (`drawDistance`, volle Darstellung) zu sehen ist:
`[PATCHES] farView` (Seite Wasser, beide Starter): 0 aus, 1 bis 4 für 1, 2, 4, 8 km, 5 alles (Vorgabe). Zum Ende hin
geht es im Dunst auf. Jenseits der Sichtweite (ab etwa der Hälfte davon) bleibt auch gezeichnetes Land nur in Umrissen.
Ob die **Nachbarwelten** überhaupt gezeigt werden, schaltet getrennt davon `distantLands`: Dass die Welten so
zusammenliegen, ist eine Annahme.

## Welten anderen Namens

Hat eine Welt keinen eingebauten Eintrag, entscheidet ihre Geographie: Teilt sie drei Viertel von rund 35 Gipfelpunkten
mit Khorinis, dem Minental oder Jharkendar (auf den Zentimeter) und ist sie nicht mehr als doppelt so weit, sieht sie
dieselben Nachbarn, soweit deren Weltdateien vorhanden sind. Von den installierten Welten trifft das `VELAYA` (Spine
26, auf Khorinis). `EINEWELT` teilt Khorinis, enthält die anderen Länder aber selbst. `[BACKDROP] VELAYA=NONE` schaltet ab.

## Grenzen

- Aus der Nähe (Berge wenige hundert Meter entfernt) sieht man die Stufen des Höhenfelds und gestreckte Texturen.
- Am Pass und an den Schnittkanten zum eigenen Land sind Flanken ergänzt.
- Die ferne Kulisse hat keine Schlagschatten und wirkt flacher als das Land der Welt.
- Unter dem Ersatzland jenseits der Sichtweite fehlen Objekte; Häuser und Bäume dort verschwinden wie bisher.

## Dunst und tiefe Wolken

Ein Gesetz für alles Land, ob von der Welt gezeichnet, Ersatzland oder Nachbar (`shader/sky/far_haze.glsl`, Durchlauf
`sky.frag` mit `LAND_HAZE`): klar bis 400 m, dann bei Stärke 100 % 800 m 23 %, 1,25 km 48 %, 2 km 70 %, 3 km 83 %,
5 km 92 %. Regler `[PATCHES] distantLandsHaze` (0 bis 200 %, 0 schaltet ihn ab). In der Farbe des Horizonts. Über dem
fernen Land und Meer liegen Bänke tiefer Wolken (`[PATCHES] lowClouds` und Wetter): dicht am Meeresspiegel, einige
Zehnermeter höher weg, sodass Grate und Gipfel herausragen; unter 350 m Entfernung nichts.

## Wüste und Binnenland

Ein offenes Meer bekommt eine Welt nicht, wenn es Land fluten würde, das sie trocken zeigt: Zählt man den Boden unter
dem Wasserspiegel, der kein Wasser über sich hat und im Umkreis von 1 km in mindestens 7 von 8 Richtungen von Land
umschlossen ist, und ist das mehr als halb so viel wie die Wasserfläche (und mindestens 5 ha), bleibt das Meer weg
(`CoastMap::floodsLand`). Die Ersatzlande enden dort auf einem Boden unter der Welt, ohne Küste und ohne Wolkenbänke.

Geprüft mit allen installierten Welten (Grundspiel, Odyssee, Spine-Mods, Archolos): Nur `DESERTOFVARANT` verliert das
Meer (Wert 1,8), alle anderen liegen bei höchstens 0,12 und behalten es. Ohne Meer waren schon vorher die Höhlen-,
Bergwerks- und Freiberg-Welten.

**Bucht am Rand einer Wüste:** Erreicht das Meer dort trotzdem den Rand, geht es nur zur offenen Seite hin weiter
(aus den Randzellen ohne Nachbarn bestimmt, ab 500 m hinter deren Mitte), landeinwärts nicht. Die Bucht von
`DESERTOFVARANT` liegt schief (6 m auf 2 km): Ein solches Meer wird im Ganzen als eine See behandelt, überall mit
denselben Wellen; das offene Meer dahinter liegt auf der Höhe seines Fußes. Ohne Brandung an seinen Küsten.

## Staubiger Dunst

Die Farbe des Dunstes folgt dem Boden der Welt: Ist sein Mittel warm und hell (Sand), werden Dunst und Himmel über dem
Horizont gelbgrau statt blau, oben bleibt der Himmel. Von selbst trifft das nur `DESERTOFVARANT`. Festlegen in Prozent,
`Gothic.ini` vor der `.ini` der Mod:

```ini
[HAZE]                 ; Gothic.ini
DESERTOFVARANT=60

[OPENGOTHIC_HAZE]      ; .ini einer Mod
MYWORLD=100
```

Der schwache Nebel des Himmelsmodells direkt vor der Kamera (`fog.frag`) bleibt unverändert.

## Offenes Meer

Ersatzland tiefer als 60 cm über dem Meer wird nicht gezeichnet, damit es keine Löcher in die Wellen schneidet.
Stehendes Wasser 50 bis 100 cm über dem Meer zählt als Meer (bei Odyssee rund 100 ha vor Jharkendar, vorher eine
glatte Platte mit gerader Kante). Schaumkronen stehen nicht mehr in einem Raster, kommen in Böenfeldern und werden ab etwa 150 bis 600 m zu weißen
Strichen längs der Kämme; erst wo ein Bildpunkt keinen mehr hält, bleibt eine gleichmäßige Tönung.

## Andere Welten einstellen

Eine Zeile je Welt, Einträge aus Dateiname, Verschiebung und wahlweise Winkel. `Gothic.ini` geht vor der `.ini` der Mod, diese vor dem
Eingebauten. Ein Eintrag mit unbekanntem Dateinamen (etwa `NONE`) schaltet die Kulisse dieser Welt ab.

```ini
; Gothic.ini
[BACKDROP]
NEWWORLD=OLDWORLD.ZEN 23766 3330 -88138 ADDONWORLD.ZEN 92938 1424 97148

; in der .ini einer Mod
[OPENGOTHIC_BACKDROP]
MYWORLD=MYVALLEY.ZEN 0 0 -90000
```

Die eingebauten Einträge gelten nur, wenn die Welt an zwei bekannten Stellen Land hat: Eine Mod, die unter einem Namen
des Spiels eine eigene Welt mitbringt, bekommt keine.

The haze over the stand-ins is thick on purpose (a third of what is left every 600 m, at most 85 %): outlines, not a
place to look at. `[PATCHES] distantLandsHaze` (0–200 %, menu Water, both starters) makes it thinner or thicker. A wish from play; the values have not been seen by a person yet.
