# Komfortfunktionen und Mod-Optionen

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

Alle Schalter stehen unter *Einstellungen → Mod-Optionen* und in beiden Modstartern (`[PATCHES]` in `Gothic.ini`).

## Seiten im Menü

Oben steht die Qualitätsstufe, darunter führen sieben Themen zu ihren Seiten; *Bild und Leistung* hat nur eine und
öffnet sie gleich. Eine Seite hat höchstens neun Einträge. Was nur mit einem anderen Schalter wirkt, steht eingerückt
darunter und ist grau, solange dieser aus ist.

| Thema | Seite | Inhalt |
|---|---|---|
| *Spielhilfen und Inventar* | *Anzeige* | Oberflächengröße, Leisten, Werte, Kompass, Questlog, Quest-Gegenstände |
| | *Inventar und Beute* | Quickloot, Inventar, großes Bild |
| | *Markierungen* | Gegenstände finden (`V`), Art, Farben, Größe, Reichweite, Deckkraft, Eigentum zeigen |
| | *Sammelbildschirm* | alles auf einem Bildschirm, Meldung „beisammen“, Schnellplätze |
| | *Speichern* | Autosave, Speicherverbot der Mods |
| | *Komfort* | Zeitraffer, Schlossknack-Hilfe, gezeichnete Karten, Lehrer-Vorschau |
| *Held und Leute* | *Bewegung* | Sprinten, Abrollen, Tauchen, Hechtsprung, Animationen |
| | *Nahkampf* | Freunde schonen, Schläge merken, Hiebweite, Ausweichen, Rundumhiebe |
| | *Bogen und Armbrust* | freies Zielen, Streuung, Dauerschuss |
| | *Leute* | Blickkontakt, Wege abkürzen, Friedensradius, Verstecken im Dunkeln |
| *Licht, Feuer und Nacht* | *Licht und Dunkelheit* | Nacht- und Mindesthelligkeit, dunkle Höhlen, Mond, indirektes Licht, Tageslänge, Dämmerung |
| | *Feuer* | echtes Feuer, Helligkeit und Reichweite, Feuer brennt, Hitzeflimmern |
| | *Fackeln bei Nacht* | wer nachts eine Fackel trägt, wann, mit Schatten bis wie weit |
| *Himmel und Wetter* | *Dunst und Sonne* | Dunst, Nebel, Bodennebel, Sonnenstrahlen |
| | *Wolken* | Spielwolken, 3D-Wolken, Schäfchen- und tiefe Wolken |
| | *Wetterhäufigkeit* | Wettertempo, Zufallswetter und Anteile |
| | *Wetter jetzt* | ein Wetter sofort starten (nur im Spielmenü) |
| *Wasser und Wind* | *Wasser* | Küstenwellen, „Wellen tragen“, Seegang, Schaum, Kräuselwellen, offenes Meer |
| | *Wind und Nässe* | Wind, Bäume im Sturm, nasses Land, Graupel, Dampf |
| *Landschaft* | *Ferne Lande* | Ferne Lande, Hinüberlaufen (nur im Spielmenü), Fernsicht, Dunst |
| | *Wiesen und Pflanzen* | erzeugtes Gras und Blumen, ihre Sichtweite, Gras weicht aus |
| | *Fenster* | echte Fenster, Fenster auch innen, Sichtweite der Fenster, Buntglas |
| | *Relief und Fels* | Relief, Normalmaps, Fels von hinten |
| *Bild und Leistung* | *Bild und Leistung* | Sichtweite, Bloom, Tiefenschärfe, Nachschärfen, Texturen glätten |
| | *Schatten in der Ferne* | bis wohin Lampen Schatten werfen und kleine Dinge Sonnenschatten |

- Beide Modstarter haben dieselben Themen als Seiten (Qt) oder Reiter (Python), mit denselben Seiten darin als
  Überschriften, in gleicher Reihenfolge. Nur im Spielmenü stehen Hechtsprung, Hinüberlaufen, „Wetter jetzt“ und das
  indirekte Licht (in den Startern je Mod gewählt).
- 🤖 Die Aufteilung nach Themen ist vom 28.12.2026. Kein Schlüssel der `Gothic.ini` wurde umbenannt.
- 🤖 Seit dem 26.12.2026 steht alles, was ohne Lampe hell oder dunkel macht, auf *Licht und Dunkelheit*: dazu kamen
  „Indirektes Licht“ (vorher *Bild*), „Tageslänge“ und „Dauer der Dämmerung“ (vorher *Himmel*). Die Fackeln der Leute
  haben die eigene Seite *Fackeln bei Nacht*. Kein Schlüssel der `Gothic.ini` wurde umbenannt, kein Wert geändert.
- 🤖 „Indirektes Licht“ bietet *Aus* und *Sondengitter* (`[ENGINE] giMethod=3`, braucht Raytracing). Conrad hat am
  26.12.2026 im Spiel gesehen, dass nur dieses Verfahren die Molerat-Höhle unter der Brücke richtig dunkel lässt; es ist
  das Verfahren, das gepflegt wird, und das der Qualitätsstufe „hoch“. Die anderen (1 Strahlsonden, 2 Surfel,
  4 Bildsonden) bleiben über die `Gothic.ini` und `-gi` erreichbar. Wer eines davon eingestellt hat, behält es: Es steht
  als weiterer Eintrag in der Auswahl, bis etwas anderes gewählt wird. Die Starter halten es genauso.
- 🤖 „Dunkle Höhlen“ (`darkCaves`) steht auf *Licht und Dunkelheit*, nicht mehr bei den Feuern. Der Regler wirkt ohne
  indirektes Licht und mit jedem Verfahren, auch mit dem Sondengitter.
- 🤖 Beim Start nennt das Log Einträge aus `[PATCHES]`, die nichts mehr liest (`flameReach`, `npcTorchRadius`,
  `rainNow`), mit dem Nachfolger. Die Einträge bleiben in der Datei stehen.
- 🤖 „RT shadows“ im Grafikmenü wirkt nur mit Schattenkarten. Mit den Software-Raytracing-Schatten, die eine Karte mit
  Raytracing von sich aus bekommt, tut der Schalter nichts; der Hilfetext sagt das jetzt.
- Von Menschen nicht geprüft.

## Qualitätsstufen

Über den Seiten steht *Qualität* mit *Niedrig*, *Mittel* und *Hoch*. Die Auswahl setzt die betroffenen Schalter einmal,
danach lässt sich jeder einzeln ändern. Passt der Stand zu keiner Stufe, steht dort *Eigene*.

| Schlüssel | Niedrig | Mittel | Hoch |
|---|---|---|---|
| `drawDistance` | 100 | 300 | 500 |
| `clouds3d` | 0 | 0 | 1 |
| `giMethod` | 0 | 0 | 3 |
| `zCloudShadowScale` (SSAO) | 0 | 1 | 1 |
| `bloom`, `sharpen`, `normalMaps`, `bumpMapping` | aus | an | an |
| `sunRays`, `lowClouds`, `groundFog`, `steam`, `heatHaze`, `stainedGlass` | aus | an | an |
| `lampShadowRange` (m) | 30 | 60 | 60 |
| `sunShadowRange` (m) | 100 | 300 | 300 |
| `realWindows` | 0 | 0 | 0 |

- Bei `sunRays`, `lowClouds`, `groundFog`, `steam`, `heatHaze`, `stainedGlass` und `bumpMapping` schaltet eine Stufe nur aus
  oder wieder an. Eine selbst gewählte Stärke bleibt; nach *Niedrig* gilt wieder die Vorgabe.
- *Hoch* ist die Spalte „Hoch (heute)“ aus [performance.md](performance.md), nicht die Vorgabe einer frischen
  Installation. Dort steht deshalb *Eigene*.
- Nicht angefasst: Spielregeln, Dunst, Nachthelligkeit, Farben, `cloudsSkipHidden`, `shadowMapResolution` und das
  Schattenverfahren.
- Beide Modstarter haben dieselbe Auswahl und den Befehl `preset [low|medium|high]`. Dort gilt eine Stufe samt
  indirektem Licht für alle Mods; eine Wahl im Spielmenü ändert das Licht nur der laufenden Mod.
- ⚙️ Die Starter-Tests vergleichen Python und Qt nach jeder Stufe.
- 🤖 Menü in einem skriptgesteuerten Lauf geprüft (Stufen durchgeschaltet, nach Änderung auf einer Unterseite
  *Eigene*). Von Menschen nicht geprüft.

## Was es gibt
- **Beute:** Quickloot auf `G` (Leiche, unverschlossene Truhe, lose Gegenstände in der Nähe; fremdes Eigentum bleibt
  liegen, abschaltbar), optional auch rechte Maustaste. Geleerte Leichen erscheinen nicht im Fokus. Siehe
  *Eigentum und Markierungen* unten.
- **Abrollen** (`smoothCollision`, aus): Der Held geht bis an ein Hindernis heran und gleitet mit dem Rest des Schritts
  daran entlang, statt sich wegzudrehen. Einzelheiten unten.
- **Sichtweite** (`drawDistance`, 300 %): Welt und Objekte werden weiter gezeichnet als im Spiel eingestellt. Nicht
  im Spiel geprüft, Bildrate nicht gemessen.
- **Finden:** `V` halten markiert lose Gegenstände, optional Truhen und Leichen mit Beute.
- **Oberflächengröße** (`interfaceSize`, 70 bis 250 %, Seite *Spielhilfen und Inventar → Anzeige*): vergrößert Fenster und Text gemeinsam, also
  Menüs, Logbuch, Statusseite, Inventar, Dialoge, Briefe und Bücher, Kapitelbild, Meldungen und Anzeigen im Bild. Kein
  Fenster wächst über den Bildschirm hinaus; auf kleinen Bildschirmen endet das Wachstum daher früher.
- **Feinabstimmung:** Die Inventargröße und die drei Regler unter *Spiel* (Untertitel, Dialoge, Logbuch) wirken
  zusätzlich. Der Logbuch-Regler vergrößert jetzt auch das Fenster; vorher wuchs nur die Schrift und brach öfter um.
- **Nicht skaliert:** Ansichten, die Mods über Ikarus/LeGo selbst zeichnen. Sie richten sich nach dem Bildschirm.
- **Inventar:** Reiter, Suche, Größe und Spalten einstellbar, ausgewählter Gegenstand dreht sich groß im Vordergrund.
- **Fackeln bei Nacht** (`npcTorchRadius`, 40 m): Wer draußen und im Umkreis ist, die Hände frei hat und steht oder
  geht, trägt von Sonnenuntergang bis Sonnenaufgang eine Fackel. Sie ist nur zu sehen: Sie liegt in keinem Inventar,
  wird nicht fallen gelassen und nicht gespeichert.
  **Fackelschatten** (`npcTorchShadowRadius`, 15 m): So nahe Fackeln werfen Schatten, fernere bis 40 m leuchten nur, ohne
  Schatten von Figuren und Gegenständen. Wände und Boden halten auch ihr Licht auf. **Nicht getestet.**
- **Feuer nur bei Leuten** (`fireRadius`, aus): Verlassene Feuer brennen nicht. Einzelheiten unten. Leuchttürme haben
  eigene Regeln, siehe „Leuchtfeuer“.
- **Weiteres:** Erfahrungsleiste, Werteanzeige, Kompass, Autosave, Rennen mit Begleitern, Zeitraffer, Schlossknack-Hilfe.
- **Konsole:** Tab ergänzt Befehle und listet mehrere Treffer.

Dinge in einem fremden Raum gelten jetzt auch von außen gesehen als fremd: Der Raum wird wie beim Helden über den
Boden darunter bestimmt (vom Nutzer gemeldet, Lehmars Haus). **Nicht getestet.**

## Abrollen (`smoothCollision`)
- **Prinzip:** Wie bei der lösungsmittelzugänglichen Oberfläche (Lee und Richards 1971,
  [doi:10.1016/0022-2836(71)90324-X](https://doi.org/10.1016/0022-2836(71)90324-X)) tastet eine Sonde ab, die 12 cm breiter ist als der
  Kollisionskörper. Sie bestimmt nur die Richtung. Was als Treffer zählt, bleibt der Körper (Radius 8 cm).
- **Grenzen:** Ein Schritt wird nie länger als ohne Schalter, soll nicht über eine Kante in die Tiefe führen und lässt freie
  Schritte unverändert. Frontal vor einer Wand und in einer Ecke bleibt der Held stehen und behält die Blickrichtung.
- **Kante knapp neben der Körpermitte:** Liegt der freie Weg nur auf einer Seite und höchstens 20 cm entfernt, rollt er
  mit 25 bis 60 % seines Tempos dorthin.
- **Ausgenommen:** NPCs, Kampfschläge, Sprung, Fall, Klettern, Schwimmen, Rutschen, Laufwege aus Skripten. Steht jemand
  im Weg oder näher als 1 m, gilt das bisherige Verhalten.
- **Gemessen** (Testfahrten in Khorinis, auf den Höfen und im Wald, je mit und ohne Schalter): keine durchquerte Wand,
  kein verlängerter Schritt. Vier von rund 58.000 Rollschritten endeten im Rutschen oder Fallen. Der Held wird viel weniger gedreht und weicht weniger zur Seite ab.
- **Nicht besser:** Vor breiten Möbeln bleibt er stehen, wo er sich ohne Schalter wegdreht und so vorbeikommt.
- **Offen:** Von Menschen noch nicht beurteilt. Nur in Gothic II gemessen, nicht in den Mods.

## Freies Zielen (`freeAimAll`, aus)
Status: 🤖 KI-geschrieben. Von Menschen nicht geprüft.

Bogen und Armbrust in jedem Gothic-II-Spiel, auch ohne die Mod Gothic Free Aim (GFA). Schalter unter *Mod-Optionen →
Held und Leute → Bogen und Armbrust*, wirkt sofort. Mods mit eigenem GFA behalten dessen Einstellungen; für sie gilt dieser Schalter nicht.

- **Bedienung, Gothic-1-Tasten** (`useGothic1Controls=1`): Aktionstaste halten (Strg oder linke Maustaste), dann
  **Vorwärts** (W) zum Schießen.
- **Bedienung, Gothic-2-Tasten:** Parade-Taste halten, dann Aktionstaste.
- **Zielen:** Die Maus dreht den Helden und kippt die Kamera. Eine Zielsperre wird dabei gelöst.
- **Kamera:** Bei gezogener Waffe über der Schulter, mit den Werten der Kamera `CamModGFA` aus GFA. Die Blickrichtung folgt
  immer der Maus; Wände und Decken rücken die Kamera nur näher.
- **Blick nach unten:** bis 75° (mit GFA-Mod wie bisher 62°). Damit ist der Boden rechnerisch ab etwa 40 cm vor dem Helden erreichbar.
- **Nahe Ziele:** Der Zielstrahl beginnt neben dem Helden, am Boden gemessen. Ohne GFA zielt der Pfeil genau auf den
  Punkt unter dem Fadenkreuz, auch ganz nah. Der Held dreht sich nicht von selbst zum Gegner.
- **Fadenkreuz:** vom Programm gezeichnet, gelb über einer Figur.
- **Fertigkeit:** Sie verengt die Streuung, siehe [aimSpread](#streuung-beim-freien-zielen-aimspread-100-).
- **Treffer und Schaden:** Was der Pfeil bis 45 m erreicht, trifft ohne zweiten Würfelwurf. Schaden wie sonst (Waffe und
  Geschick gegen Rüstung). Getroffen wird in derselben Fläche wie von allen Pfeilen.
- **Flug:** Anfangs ohne, danach mit wenig Schwerkraft.
- **Haltung:** Der Held richtet Bogen und Armbrust auf den Zielpunkt aus, auch nach oben und unten.
- **Nicht enthalten:** Zauber, Bewegen beim Zielen, Kopftreffer, Zugkraft und
  Rückstoß (nur mit GFA). Gothic 1 bleibt unverändert.
- **Herkunft:** Kamerawerte (und mit GFA-Mod die Streuformel) nach [Gothic Free Aim](https://github.com/szapp/GothicFreeAim),
  Copyright (c) 2016-2024 Sören Zapp, MIT-Lizenz.
- **Geprüft** (nur mit einem vorübergehenden Testtreiber, Gothic II, Gothic-1-Tasten, Bogen): Ziehen, Kamera, Drehen
  mit der Maus, Treffer am Ork in 8 m; Blickwinkel draußen und in drei Innenräumen; am Schaf in 80, 100, 150 und
  300 cm bei Fertigkeit 100 alle 16 Pfeile, bei denen das Fadenkreuz eine Figur meldete; Fadenkreuz im Bild.
- **Nicht geprüft:** Gothic-2-Tasten, Armbrust, Velaya, Mods mit GFA.
- **Offen:** Die Wirkung der Fertigkeit ist nicht belegt. Gegen den Ork in 8 m traf auch Fertigkeit 10 jedes Mal.
- **Bekannt:** Befreundete Figuren nehmen keinen Schaden und reagieren auf den Beschuss. Liegt eine Geländekante im Weg,
  kann der Pfeil hängenbleiben, obwohl die höhere Kamera darüber hinwegsieht (vermutet).

## Schläge merken (`attackBuffer`, an)
Status: 🤖 KI-geschrieben. Im Spiel nicht geprüft, von keinem Menschen getestet.

**Verlorene Tastendrücke** (gilt immer, ohne Schalter):
- Ein Loslassen wirkt erst nach dem nächsten Simulationsschritt. Vorher löschte das Loslassen irgendeiner Taste den noch
  nicht verarbeiteten Schlag, auch den eigenen, wenn er kürzer als ein Bild war.
- Die Tastenwiederholung von X11 (Loslassen und Drücken bei gehaltener Taste) wird erkannt und verworfen. Vorher löschte
  sie frisch gedrückte Schläge und drückte gehaltene Richtungen immer neu, was die Kombo abbrach. Folge: eine gehaltene
  Richtung ist ein Schlag, nicht eine Reihe.
- Seitenhiebe und andere Ketten starten ohne den Zustand der vorigen Kette (vorher konnte eine abgebrochene Kombo die
  nächste gleich mit sperren).
- Der gleiche Seitenhieb, im Fenster erneut gedrückt, beginnt neu; vorher brach der Druck ihn nur ab (nur beim Helden).

**Merken** (`attackBuffer`):
- Ein Schlag wird gehalten, wenn er höchstens 200 ms später möglich ist: kurz vor dem Kombofenster oder kurz vor dem
  Ende eines Schlags. Ein früherer Druck bricht die Kombo wie bisher, der Takt zählt also weiter.
- Läuft etwas ohne Kombofenster (Waffe ziehen, Anhalten, Taumeln, Parade, Rückwärtssprung), wird er höchstens 700 ms
  gehalten. Eine danach gedrückte Parade verwirft ihn.
- **Gemessen** (Daten des Spiels, HUMANS_1HST1, 25 Bilder je Sekunde): das erste Fenster öffnet 480 ms nach Beginn des
  Schlags, die weiteren 560 ms nach Beginn ihres Schritts.
- **Annahme:** Ob das Original frühe Drücke merkt, ist nicht belegt; die 200 ms sind gesetzt, nicht gemessen.
- **Geprüft:** Übersetzung, Test `attack-buffer` (Zeitrechnung, Verfallen, Tastenwiederholung). Nicht im Spiel.
- `[PATCHES] attackLog=1` schreibt je Schlagdruck in `log.txt`, was daraus wurde.

## Hiebweite (`meleeReach`, 30 cm)
Status: 🤖 KI-geschrieben. Von Menschen nicht geprüft.

- **Befund:** Der zweite Hieb einer Kombo traf oft nicht. Ereignis, Kombo und Winkel stimmten, nur der Abstand war zu
  groß. Das Zurücktaumeln (Scavenger: 76 cm) ist größer als der Schritt der Heldin im zweiten Hieb (etwa 50 cm), und
  oft weicht das Tier danach noch zurück.
- **Reichweite in den Spieldaten** (Velaya, Degen oder Rapier gegen Scavenger): 60 + 100 + 70 = 230 cm, gemessen
  zwischen den Körpermitten.
- **Jetzt:** Die Hiebe des Helden reichen um `meleeReach` Zentimeter weiter (0 bis 80, 0 wie vorher). Gegner und ihre
  KI bleiben unverändert.
- **Annahme:** Das Original prüft im Trefferbild die Berührung von Waffe oder Hand mit dem Gegner, OpenGothic nur den
  Abstand. Wie weit das Original damit reicht, ist nicht belegt; die 30 cm sind gesetzt, nicht gemessen.
- **Gemessen** (Testtreiber, Gothic II, Degen ohne Talent, Scavenger): Ohne Zusatz verfehlte der zweite Hieb, wenn er
  234 bis 336 cm entfernt war. Mit 30 cm traf ein zweiter Hieb bei 242 cm; bei 262 cm und mehr weiterhin nicht.
- **Nicht geprüft:** Velaya, andere Gegner, Seitenhiebe, Zweihänder, Fäuste.

## Ausweichen nur durch Abstand (`dodgeByDistance`, an)
Ein Rückwärtssprung schützt nur, wenn er aus der Reichweite führt, für Helden wie Gegner. Vorher galt jeder Schlag von
vorn als ausgewichen, solange die Bewegung lief, auch wenn das Tier an einem Baumstumpf klemmte. Eine Parade mit
Parierfenster wirkt wie bisher. Status: baut; **nicht getestet**.

## Nicht geprüft oder offen
- Freies Zielen muss noch abgestimmt werden (Conrad, 23.12.2026): Auf sehr kurze Entfernung sind Steuerung und
  Zielauswahl nicht frei.
- Oberflächengröße: von der KI bei 3440x1384 mit Bildschirmfotos in Velaya und Gothic II geprüft (70, 100, 200, 250 %).
  Nicht geprüft: kleine Fenster, Android, Gothic 1, Mauswahl in vergrößerten Dialogen.
- Von Conrad im Spiel bestätigt (23.12.2026): das große Gegenstandsbild im Inventar funktioniert.
- Quickloot-Erweiterungen, Beutemarkierung und Inventargröße sind nicht im Spiel bestätigt.
- Die Regel für fremdes Eigentum ist den Skripten von Velaya nachgebaut, nicht aus ihnen aufgerufen. Andere Mods und
  das Originalspiel können im Einzelfall anders urteilen.
- Die Funktionen sind eigene Nachbauten, nicht die Union-Plugins.

## Eigentum und Markierungen
Status: 🤖 KI-geschrieben, mit skriptgesteuerten Läufen geprüft; **von Menschen nicht getestet**.

**Was als fremdes Eigentum gilt** (`common/game/property.cpp`, nach `B_AssessTheft`, `C_IsTakenItemMyPossession` und
`C_IsUsedMobMyPossession` der Velaya-Skripte):

- Was der Held selbst fallen gelassen hat, ist seins.
- Gehört ein Gegenstand einer Figur (auch die fallen gelassene Waffe), ist er fremd, solange eine Figur dieser Art
  lebt und nicht Feind des Helden ist. Bei Bewusstlosen zählt nur die dauerhafte Haltung (oder die der Gilde), nicht
  die Wut aus dem gerade verlorenen Kampf.
- Fallen Gelassenes trägt jetzt die Markierung `ITEM_DROPPED` der Skripte. Räume zählen dafür nicht, nur der Besitzer.
  Ohne die Markierung meldeten die Skripte auch die Waffe eines besiegten Gegners in einem öffentlichen Raum als
  Diebstahl.
- Alles andere in einem Raum mit Gilde (auch öffentliche Räume wie Schänken), die nicht die des Helden ist, ist fremd.
  Ebenso Truhen mit fremdem Besitzer oder fremder Gilde. Räume von Gilden, die den Helden ohnehin bekämpfen
  (Banditenlager), zählen nicht.
- Durchsuchen von Toten ist nie Diebstahl. Bewusstlose rührt Quickloot nicht an.

**Quickloot** (`quickLootNoTheft`, an) nimmt nichts Fremdes, weder vom Boden noch aus Truhen, und meldet das einmal je
Tastendruck. Die **Aktionstaste** nimmt weiterhin alles, was man ansieht; mit *Eigentum zeigen* (`ownedHint`, an) steht
der Name dann rot mit dem Zusatz „fremdes Eigentum“.

**Markierungen** (`V` halten), Seite *Spielhilfen und Inventar → Markierungen*:

| Schalter | Werte | Vorgabe |
|---|---|---|
| `locatorStyle` | 0 Punkt, 1 Punkt mit Namen, 2 Rahmen, 3 Drahtkugel (wie bisher) | 1 |
| `locatorColors` | 0 nach Art (Farben von ItemMap), 1 nach Besitz: grün frei, rot fremd, gold Quest | 1 |
| `locatorSize` | 50 bis 300 % | 100 |
| `locatorRange` | 5 bis 60 m, auch hinter Wänden | 20 |
| `locatorOpacity` | 20 bis 100 % | 100 |
| `itemLocatorLoot` | Truhen und Leichen mit Beute | an |

Fremdes steht außerdem als gerade, Freies als über Eck gestelltes Quadrat da. Namen, die sich überdecken würden,
rücken nach oben; findet einer keinen Platz (oder sind schon 40 da), bleibt nur die Markierung. `locatorRange` ersetzt
`radius` aus `[ITEMLOCATOR]` (bisher 11 m).

## Streuung beim freien Zielen (`aimSpread`, 100 %)
Ohne die Mod Gothic Free Aim ist der Fehler des Pfeils normalverteilt, seitlich und in der Höhe unabhängig
voneinander. Der gezeichnete Kreis ums Fadenkreuz hat den Radius 2 σ: etwa 86 % der Pfeile landen darin, der Rest
außerhalb, höchstens bei 3,5 σ (dem 1,75-fachen Kreisradius). Der halbe Öffnungswinkel des Kreises folgt dem Talent:
15° bei 10 %, 10° bei 30 %, 5° bei 60 %, 1,5° bei 100 %, dazwischen linear, höchstens 20°; σ ist die Hälfte davon.
`aimSpread` skaliert Kreis und σ. Die Werte stammen aus Conrads Erfahrung mit dem Bogen und aus dem Spiel. Auch das
Spannen und Nachladen folgt dem Talent: 75 % des Animationstempos ohne Talent, 110 % bei 100 %. Ersetzt für diesen
Fall die Streuformel aus GFA; mit GFA-Mod bleibt alles wie bisher.
Status: Verteilung mit dem Test `FreeAimTests` geprüft; **nicht von einem Menschen getestet**.

## Haltung beim Zielen mit Bogen und Armbrust
Status: 🤖 KI-geschrieben. Von Menschen nicht geprüft.

- **Befund:** Die neun Zielposen (`c_bow_1…9`, `c_Cbow_1…9`: oben, gerade, unten, je links, Mitte, rechts) wurden
  nicht gemischt. Ohne Ziel blieb der Bogen waagrecht; mit Ziel wurde eine der neun Posen gewählt, erst ab 45° Höhe
  eine andere als die gerade.
- **Jetzt** (nur Gothic II): Die vier benachbarten Posen werden so gemischt, dass der Pfeil dorthin zeigt, wohin er
  fliegt, beim freien Zielen wie mit Zielsperre und bei NPC-Schützen. Der Winkel folgt laufend; beim Ziehen und
  Weglegen wird in 0,2 s ein- und ausgeblendet. Gilt nur für das Bild und den Startpunkt des Pfeils, nicht für Treffer
  oder Schaden.

## Feuer nur bei Leuten (`fireRadius`, aus)
Seite *Licht, Feuer und Nacht → Feuer*, 0 bis 100 m. Bei 0 brennen alle Feuer immer. Sonst brennt ein Feuer nur, solange jemand so nah ist.

- **Was dazugehört:** Flammen und Rauch, das Licht, der Schein an Fackeln und das Knistern von Lagerfeuern, Herden,
  Fackeln, Lampen und Kerzen der Welt. Teile am selben Ort gelten als ein Feuer und gehen gemeinsam an und aus.
- **Wer zählt:** lebende Menschen, Orks (auch Ork-Sklaven), Goblins und Echsenmenschen, nach den Gildenkonstanten der
  Skripte. Der Held zündet kein Feuer an, verlassene bleiben kalt; er hält nur brennende am Leben (siehe unten).
- **Wer nicht zählt:** Tiere, Monster, Skelette (auch Goblin-Skelette), Zombies und untote Orks.
- **Ruhe:** Angezündet wird bei `fireRadius`, gelöscht erst 3 m (ab 15 m Radius: 20 %) weiter draußen. Solange der Held
  höchstens 6 m entfernt ist, geht ein brennendes Feuer nicht aus. Licht und Ton blenden in 1,5 s ein und aus.
- **Warme Lampen ohne Flamme** (etwa in verlassenen Höhlen, mehr rot als blau, ab 2,5 m Reichweite) gehen mit aus;
  kühle und bunte Lichter von Kristallen oder Magie bleiben. Nicht getestet.
- **Unberührt:** Skript- und Trigger-Effekte, per Skript eingefügte Objekte, Zauber, Fackeln in der Hand oder am Boden.
  Holz, Glut und das Feuergestell bleiben sichtbar. Spielstände ändern sich nicht.
- **Kosten:** Zweimal je Sekunde eine Prüfung; gemessen 0,15 ms im Mittel, höchstens 0,35 ms (731 Feuer, 439 Personen,
  Gothic II).

**Geprüft** (🤖, Skriptläufe im Testfenster, nicht von einem Menschen gespielt):
- Gothic II, Khorinis, nachts, 20 m: verlassenes Lager mit und ohne Option (Bildschirmfotos), Einblenden beim Herantreten
  des Helden, Ausgehen nach seinem Weggehen, Speichern und Laden, Knistern der Fackeln stumm und wieder da, Abschalten
  der Option.
- Positionen ferner NPCs: Von den Personen weiter als 100 m vom Helden standen 98 bis 100 % höchstens 5 m von ihrem
  Tagesablaufpunkt (neues Spiel, geladener Spielstand, nach Zeitsprung).
- Velaya (Spielstand, Nacht): Entscheidungen passen zu den Abständen; Orks, Goblins und Echsenmenschen zählen.

**Nicht geprüft oder offen:**
- Gothic 1, Archolos und andere Mods. Flammen mit anderen Effektnamen als `FIRE…`, `TORCH…`, `COALGLOW…`,
  `CAMPFIRE…` und `FIRE_COMPLETE` brennen weiter.
- Ein Feuer anzünden oder löschen, weil ein NPC im laufenden Tagesablauf kommt oder geht, wurde nicht beobachtet
  (nur mit dem Helden).
- Feste Lichter der Welt ohne sichtbare Flamme in der Nähe leuchten weiter.
- Das Knistern, das an Herdstellen mit Zustand (`oCMobFire`) aus deren Vorlage kommt, liegt schon bisher nicht am Feuer
  und wird nicht mitgeschaltet.
- Das Menü hat keine englische Übersetzung im Qt-Starter, wie die beiden Regler für die Feuerhelligkeit.

## Leuchtfeuer (Leuchttürme) 🤖
Ein großes Feuer hoch auf einem Turm folgt eigenen Regeln. Es gibt keinen Schalter und keine Regel für eine bestimmte
Person. Von Menschen nicht geprüft.

- **Was als Leuchtfeuer gilt:** eine Lagerfeuerflamme (`FIRE.PFX`, `FIRE_HOT.PFX`, `CAMPFIRE…`), unter der das Gelände
  in 8, 12 und 20 m Umkreis in allen acht Richtungen mindestens 8 m tiefer liegt. Nur das Gelände zählt, keine Objekte.
  Fackeln, Kerzen und mittelgroße Flammen (`FIRE_MEDIUM.PFX`) zählen nicht.
- **Gefunden in den Leveln** (Auszählung der Level-Dateien mit `WorldStatTool`, nicht im Spiel gesehen außer Velaya):
  Khorinis, Velaya und L'Hiver je genau eines (Jacks Leuchtturm); Minental, Jharkendar, die Odyssee-Hauptwelt und die
  Archolos-Hauptwelt keines. Feuer, die erst ein Skript aufstellt, waren dabei nicht sichtbar.
- **Wann es brennt:** solange jemand im Turm ist, der dem Helden nicht feindlich gesinnt ist: höchstens 12 m
  waagerecht und zwischen 25 m unter und 3 m über der Flamme, am Leben, bei Bewusstsein und nicht weggeparkt. Menschen
  und die anderen Völker, die Feuer halten, zählen; der Held zählt nicht. Feindliche Besetzer (Banditen) zünden nichts an.
- **Keine Abstandsregeln:** `fireRadius` spielt keine Rolle, und das Feuer brennt nicht nach, wenn der Wärter fort ist.
  Bei `fireRadius` 0 brennt es wie alle Feuer immer.
- **Tag und Nacht:** Mit „Laternen bei Nacht“ (`lampsAtNight`) brennt es nur nachts, sonst rund um die Uhr. „Lagerfeuer
  ruhen tags“ gilt für Leuchtfeuer nicht.
- **Aus der Ferne:** Ab etwa der halben Sichtweite der Partikel wird an der Flamme ein kleiner Leuchtpunkt mit Schein
  gezeichnet, nie kleiner als wenige Bildpunkte und auch jenseits der Sichtweite. Gelände davor verdeckt ihn.
- **Gesehen** (🤖, Testfenster, Velaya, 1 Uhr nachts, Bilder aus verschiedenen Entfernungen): Mit Jack im Turm ist der
  Punkt auch von der Stadt und aus der größten Entfernung zu sehen. Sind die Leute im Turm tot oder dem Helden
  feindlich, bleibt der Turm dunkel. In Velaya ist nachts auch Brian im Turm: Ohne Jack allein zündet er das Feuer an.
- **Nicht geprüft:** die Quest, in der Banditen den Turm besetzen (echte Banditen und wo Jack dann steht), andere Mods
  im Spiel, Tageslicht.

## Reiter „Neu“ im Inventar 🤖

Mit der erweiterten Inventaransicht (`advInventory`) gibt es neben *Alles* den Reiter **Neu**: die zuletzt erhaltenen
Arten von Gegenständen (bis 60, ohne Gold), das Neueste zuerst. Die Reihenfolge steht im Spielstand in einem eigenen
Eintrag (`game/recent-items`), den ältere Fassungen übergehen; ältere Spielstände beginnen mit leerem Reiter.
**Nicht getestet.**

## Essen bleibt nicht in der Hand 🤖

Wird eine Figur beim Essen oder Trinken unterbrochen, blieb der Gegenstand in ihrer Hand. Läuft keine Bewegung mit dem
Gegenstand mehr, wandert er nach zwei Sekunden zurück ins Gepäck (nicht beim Helden). Kein Schalter. **Nicht getestet.**

## Tragbare Fackeln brennen trotz „Feuer nur bei Leuten“ 🤖

Fackeln in der Hand oder am Boden wurden als Feuer der Welt geführt und blieben bei eingeschaltetem Radius dunkel (vom
Nutzer in Velaya gefunden). Jetzt gehören sie nicht mehr dazu (`Vob::Carried`). **Nicht getestet.**

Ebenso bekommen getragene Fackeln keinen Linsenschein mehr; er stand als weiße Kugel daneben. **Nicht getestet.**

## Keine Fackel am Licht (`npcTorchLightDistance`, 8 m) 🤖

Wer draußen näher als 8 m an einem brennenden, ortsfesten Licht ist, trägt keine Fackel; zwischen 8 und 20 m
entscheidet für jede Person und Nacht der Zufall, weiter weg trägt jeder eine. **Nicht getestet.**

Der Radius ist auf 70 m angehoben (Regler bis 100 m). Von Leuten, die näher als 6 m beisammenstehen, trägt nur eine
Person eine Fackel. **Nicht getestet.**

Feuer und Lichter in Räumen des Levels brennen mit „Feuer nur bei Leuten“ höchstens für Leute im Umkreis von 20 m,
auch wenn der Radius größer eingestellt ist: Häuser ohne Bewohner bleiben dunkel. **Nicht getestet.**

Der Einschalt-Radius entfällt (`npcTorches`, an/aus): Fackeln leuchten bis 200 m (höchstens 64, die nächsten zuerst),
damit es beim Näherkommen nicht plötzlich hell wird; bis „Fackelschatten“ (15 m) mit Schatten, sonst hält nur die Spielwelt
(Wände, Boden) das Licht auf. Das ersetzt
die Angaben zu `npcTorchRadius` weiter oben. **Nicht getestet.**

## Reichweite von Kerzen und Lampen (`lampReach`, 100 %; früher `flameReach`, 200 %) 🤖

Ihr Licht endete als harter Kreis (Lampe 4,2 m). Die Helligkeit in der Nähe bleibt, der Rand liegt doppelt so weit.
**Nicht getestet.**

Die Skala heißt jetzt `lampReach`: 100 % ist die oben genannte doppelte Reichweite (50 bis 200 %).

Fackeln werden 60 Minuten vor Sonnenaufgang weggesteckt (`npcTorchDawn`), angezündet bei Sonnenuntergang.

## Freunde schonen: der zweite Hieb zählt 🤖

Ein erster Hieb auf einen Freund bleibt ohne Wirkung; ein weiterer innerhalb von 6 s auf denselben zählt, und so lange
die Hiebe weitergehen auch die folgenden (nötig etwa, um Rukhar in Velaya niederzuschlagen). Begleiter werden immer
geschont. Pfeile bleiben wie zuvor. **Nicht getestet.**

Beim ersten, wirkungslosen Hieb steht kurz „Freund verschont - noch ein Hieb trifft“ auf dem Bildschirm (mit
Gamepad-Rückmeldung). Dass der zweite Hieb zählt, hat der Nutzer im Spiel gesehen; die Meldung ist **nicht getestet**.

## Zwei Schönheitsfehler 🤖

- Tiere und Monster, die sich dem Boden anpassen, nehmen die Neigung der Standfläche (140 cm breit), erst ab 8° und ab
  14° ganz: eine kleine Delle stellt sie nicht mehr schief.
- Wer den Helden per Skript weggeschickt hat (Torwache), spricht ihn 20 s lang nicht wieder an, solange er sich
  entfernt; kommt er zurück, sofort wieder. **Beides nicht getestet.**

## Laternen bei Nacht (`lampsAtNight`, an) 🤖

Lampen und Laternen im Freien brennen wie die Fackeln von Sonnenuntergang bis kurz vor Sonnenaufgang (mit „Feuer nur
bei Leuten“ zusätzlich nur bei Leuten). **Nicht getestet.**

Das gilt auch für die Laternenpfähle, die ein Skript schaltet (`Wld_SetMobRoutine` "FIREPLACE": Khorinis um 20 Uhr),
und für Welten, deren Skripte gar nichts schalten (Legend of Ahssûn: dort blieben sie dunkel). „Feuer nur bei Leuten“
wirkt auf diese Pfähle nicht. Eine Fackelflamme ohne jedes Licht in der Nähe (ebenfalls Ahssûn, an der Kneipe)
bekommt eines. **Von keinem Menschen gesehen.**

## Flammen in Laternen (`lanternGlow`, an) 🤖

Die Straßen- und Wandlaternen von Gothic II haben nur Gitterwerk. Sie bleiben nachts so durchsichtig wie am Tag, innen
flackert eine kleine Flamme. Die Öllampe hat ein geschlossenes Glas, das warm glüht. Seite *Licht, Feuer und Nacht →
Fackeln bei Nacht*. Von der KI an Standbildern in Velaya geprüft, **nicht von Menschen getestet**.

- **Welche:** die Straßen- und Wandlaternen (`FIREPLACE_NW_LAMP_01`, `NW_CITY_STREETLAMP_01`) und die Öllampe
  (`NW_CITY_OILLAMP_01`) von Gothic II, auch in Velaya, und jedes andere Modell mit denselben Texturen
  (`OBJ_CITY_STREETLAMP_02`, `NW_MISC_OILLAMP_02`). Kerzen und Fackeln bleiben, wie sie sind.
- **Flamme mit `realFire`:** Die Flamme des Spiels in der Laterne wird als kleine berechnete Flamme gezeichnet, an
  die Größe des Gitterkorbs angepasst, ohne Wind, ohne Rauch und ohne Strömungsgitter. Sie flackert mit dem Licht der
  Laterne; das Gitterwerk verdeckt sie.
- **Ohne `realFire`:** Es bleiben die Partikelbilder des Spiels.
- **Glas der Öllampe:** glüht, solange eine Flamme der Welt höchstens 1,5 m entfernt brennt, und flackert mit ihr.
- **Fern:** ab 30 bis 70 m kommt für jede brennende Laterne ein kleiner warmer Punkt dazu, der nie kleiner als etwa
  drei Pixel wird.
- **Kosten:** kein zusätzliches Licht und kein Schatten. Mit `realFire` zählt jede nahe Laterne zu den höchstens 48
  Flammen, die berechnet werden.
- **Geprüft** (🤖, Velaya, 30.12.2026): nachts aus der Nähe, 30 und 80 m mit berechneter Flamme (etwas kleiner als
  jetzt) und aus der Nähe mit dem Partikelbild. **Nicht angesehen:** die endgültige Flammengröße, das Flackern in
  Bildfolgen, Tag, Öllampen nach dem Umbau, Regen und Sturm.

## Ecken abkürzen (`pathShortcuts`, aus) 🤖

Seite *Held und Leute → Leute*. Figuren, die auf dem Wegnetz laufen, lassen den nächsten Wegpunkt aus, wenn der gerade Weg zum
übernächsten frei ist. Vorher wird dieser Weg in Schritten von 30 cm gegen die Kollisionsgeometrie durchgespielt:

- Boden unter jedem Schritt (auch links und rechts vom Körper), keine Stufe über 40 cm, nichts Rutschsteiles.
- Körper und Strahlen in Kniehöhe und Hüfthöhe treffen weder Wand noch Zaun noch Gegenstand, auch keine andere Figur.
- Nicht tiefer ins Wasser als das Wegnetz selbst, durch keine Schadenszone (`oCTouchDamage`).
- Nie an Leitern oder Türen vorbei, nicht durch Feuerstellen, Betten, Bänke. Eine Ecke bleibt auch, wenn die beiden
  ersetzten Kanten selbst nicht einfach begehbar sind (Sprung, Klettern).

Geprüft wird beim Erreichen eines Wegpunkts und danach höchstens zweimal je Sekunde. Höchstens 20 m je Abkürzung.
Ausgenommen sind der Held, seine Begleiter, Figuren mit einem Kampfziel und Figuren fern vom Helden. Der aktuelle
Wegpunkt einer Figur (`Npc_GetNextWP`, `Npc_IsOnFP`) ist dann der fernere, auf den sie zuläuft. Das Ziel selbst wird
nie ausgelassen. Spielstände ändern sich nicht.

Kommt eine Figur nach einer Abkürzung 3 s lang ihrem Wegpunkt nicht näher, geht sie auf dem gewöhnlichen Wegnetz weiter
und kürzt 60 s lang nicht ab. **Nicht getestet.**

**Kürzeste Wege** (immer, ohne Schalter): Die Wegsuche liefert jetzt den nach Länge kürzesten Weg
(Dijkstra, *Numerische Mathematik* 1 (1959) 269, [doi:10.1007/BF01386390](https://doi.org/10.1007/BF01386390)). Vorher
brach sie ab, sobald alle Startpunkte erreicht waren, und zog so manchmal einen Weg mit weniger, aber längeren Kanten vor.

🤖 Skriptlauf in Velaya (40 Figuren, je 160 Wege ohne und mit Schalter): angekommen 151 von 160 in beiden Läufen
(dieselben 9 Wege scheitern beide Male), kein Sturz, kein Wasser. Mit Schalter 446 Abkürzungen, die 151 Wege im Mittel
11 % schneller (31,7 auf 28,1 s). Eine Prüfung kostet im Mittel 0,09 ms, höchstens 2 ms.

Kürzeste Wege, gemessen an je 20 000 Wegpunktpaaren unter 100 m Luftlinie: 1,6 bis 2,8 % der Wege sind jetzt anders,
diese im Mittel 3 bis 4 % kürzer (im Extremfall war der alte Weg 91 % länger). Die Suche kostet 12 statt 5 µs, über die
ganze Welt 58 statt 24 µs.

**Nicht von einem Menschen getestet.** Nicht abgedeckt: Lava ohne Schadenszone, Auslöser, die eine Figur auf dem
ausgelassenen Stück berührt hätte.

## Folgen ohne Umwege (`followDirect`, an) 🤖

Seite *Held und Leute → Leute*. Wer dem Helden nachläuft (AI_GotoNpc), ein Begleiter oder eine Figur in einem
`FOLLOW`-Zustand nahm oft das Wegnetz, auch wo man geradeaus gehen kann: Die gerade Prüfung reichte nur 30 m, sah über
Kuppen und Senken nichts, und wer einem laufenden Helden nachsetzt, „kommt nicht näher“ und galt damit als
steckengeblieben. Vom Wegnetz ging es erst nach 3 s wieder herunter.

Jetzt wird dreimal je Sekunde geprüft:

1. **Gerade**, wenn der Weg (bis 40 m) Schritt für Schritt begehbar ist: Boden auch links und rechts, keine Stufe über
   40 cm, nichts Rutschsteiles, keine Wand, kein Zaun, keine Schadenszone, Wasser höchstens brusttief. Andere Figuren
   zählen dabei nicht.
2. Sonst **auf der Spur des Helden**: zum jüngsten Punkt seines Weges (ein Punkt je Meter, die letzten rund 250 m), der
   so erreichbar ist. Jeder Schritt wird wie oben geprüft, Sprünge, Klettern, Schweben und Teleports des Helden führen
   den Folgenden also nirgends hin. Die Spur gibt es nur für den Helden und wird nicht gespeichert.
3. Sonst wie bisher über das Wegnetz, mit erneuter Prüfung nach 1 und 2.

Kommt jemand so 1,5 s nicht vom Fleck, gilt 4 s lang wieder das Wegnetz. Wer niemandem folgt, läuft wie bisher.

**Nicht getestet, auch nicht im Spielfenster.** Geprüft ist nur die Spur selbst (`tests/follow`) und dass es baut. Offen:
schmale Stege und Türen (die seitliche Prüfung kann dort „nicht frei“ sagen, dann bleibt das Wegnetz), Kosten bei vielen
Folgenden, Leitern.

## Ferne Figuren stehen am Ziel ihrer Routine (immer an) 🤖

Das Original nimmt Figuren fern vom Helden aus der Welt und setzt sie am Punkt ihrer Tagesroutine wieder ein. Skripte und
Welten rechnen damit (Velayas Brahim kommt zu Fuß nicht von seinem Berg). Hier bleiben alle aktiv. Wer mehr als 60 m vom
Helden entfernt zum Punkt seiner Routine läuft, wird deshalb dorthin versetzt: nach 3 s, sobald der Spieler weder die
Figur noch das Ziel sieht, spätestens nach 20 s. Ausgenommen sind Begleiter, Kämpfende, Sprechende und Zustände mit
`FOLLOW`, `GUIDE`, `ESCORT`, `FLEE`, `ATTACK` im Namen. Der Aktivradius des Originals ist nicht belegt; genommen sind die
60 m, ab denen OpenGothic eine Figur als fern führt.

**Nicht getestet.**

## Ungesehene Wege abkürzen (`skipUnseenWalk`, aus) 🤖

Seite *Held und Leute → Leute*. Läuft eine Figur im Tagesablauf oder auf Befehl eines Skripts einen längeren Weg und kann der Spieler
sie nicht sehen, wird sie auf diesem Weg vorgerückt, so weit er ungesehen bleibt. Ankommen sieht man sie zu Fuß. Gedacht
für Szenen, die auf jemanden warten, etwa Rukhar in Velayas Quest „Der Spanner am Wasserfall“.

- **Ungesehen** heißt: seit 3 s außerhalb des Bildes oder hinter dem Gelände, und mindestens 15 m von Held und Kamera.
  Nur das Weltmesh verdeckt; Zäune, Bäume und als Objekte gebaute Häuser nicht, im Zweifel gilt die Figur als sichtbar.
- Vorgerückt wird nur um mindestens 10 m, nie in den sichtbaren Teil, nie an Türen oder Leitern vorbei, nicht über
  Sprünge oder tiefes Wasser. Die letzten 3 m bis zum Ziel werden immer gelaufen.
- **Ausgenommen:** Held, Begleiter, Figuren im Kampf oder Gespräch, Zustände mit `FOLLOW`, `GUIDE`, `ESCORT`, `FLEE`,
  `ATTACK` im Namen, AI_GotoNpc (Folgen).
- Zusätzlich (**nicht getestet**): Ein Mensch, der seinem Wegpunkt 6 s lang nicht näher kommt, oder auf dem Weg zu
  einer Person 3 s stillsteht, wird an den nächsten Punkt seines Wegs versetzt, wenn der Spieler weder ihn noch den
  Punkt sieht (ohne die Grenzen oben).
- Der aktuelle Wegpunkt wandert mit. Spielstände ändern sich nicht.

🤖 Skriptlauf in Velaya (25 Figuren, 75 Wege von 40 bis 120 m nahe beim Helden, der sich alle 7 s dreht): alle kamen
mit und ohne Schalter an; im Mittel 52 s ohne, 8 s mit. Keiner der 96 großen Sprünge lag nach einer zweiten, dichteren
Prüfung (gleiche Verdeckungsregel: nur Weltmesh) im Bild. Eine Prüfung kostete im Mittel 0,7 ms, einmal 97 ms (Ursache
nicht geklärt). Danach wurde eine Grenze von 3 ms je Prüfung eingebaut, die nicht nachgemessen ist.

**Nicht von einem Menschen getestet.** Nicht geprüft: die Quest selbst, Spiegelungen und Schatten einer vorgerückten
Figur, durchscheinende Teile des Weltmeshs (sie gelten als Deckung), Auslöser auf dem übersprungenen Stück, Skripte, die
die Gehzeit erwarten.

## Echtes Feuer (`realFire`, aus) 🤖

Seite *Licht, Feuer und Nacht → Feuer* im Spielmenü, beide Modstarter; `[PATCHES] realFire` in `Gothic.ini`.

| Wert | Bild |
|---|---|
| 0 | wie im Original (Vorgabe): Flammen aus Partikelbildern, keine zusätzlichen Kosten |
| 1 | Flammen von Fackeln, Lagerfeuern, Herdfeuern und Kerzen als berechnetes Volumen |
| 2 | wie 1, dazu eine Strömungsrechnung für die Fackel des Helden und die zwei nächsten Lagerfeuer |

Die erste Fassung (Stufe 1 und 2 vom 25.12.2026) sah nach dem Urteil des Spielers nicht nach Feuer aus: weiche, runde
Wolken ohne Zungen. Die Flamme ist seitdem neu gebaut (`shader/fire/flame.glsl`).

- **Form (1):** Je Flamme wird der Sehstrahl jedes Bildpunkts durch einen Quader geschritten. Das heiße Gas ist, was
  unter einem Höhenfeld über dem Brennstoff liegt; die Gipfel des Felds wandern, das sind die Zungen. Alles wird durch
  Rauschen nachgeschlagen, das aufsteigt (oben schneller als unten) und nach oben hin stärker zur Seite drückt: Falten
  entstehen am Brennstoff, laufen zur Spitze und reißen dort Taschen ab, die verlöschen. Der Rand ist scharf, wie die
  dünne Schicht, in der eine Flamme brennt. Die Flamme atmet (Ringe laufen hoch: Fackel etwa 4 je Sekunde, Lagerfeuer
  etwa 2,6; nach Augenmaß gewählt). Es wird hier nichts Physikalisches gelöst, die Form ist auf das Aussehen gebaut.
- **Farbe:** glühender Ruß. Der Farbton folgt dem Planckschen Strahlungsgesetz für 1000 K (Spitzen, Rand) bis 1850 K
  (Kern), ausgewertet bei 610, 550 und 465 nm; die Helligkeit ist nach Augenmaß gewählt. Die Werte sind im Kern heller
  als Weiß: die Tonwertkurve des Spiels macht daraus Gelb bis Gelbweiß, wie eine Kamera, und das Bloom bekommt sein
  Licht. Am Fuß von Fackel und Kerze ein schwacher blauer Saum, über dem Brennstoff ein weicher Ansatz.
- **Übergang nach oben und zum Rauch:** Wo die Flamme endet, glüht der Ruß nicht mehr, ist aber noch da: ein dünner
  Schleier über den Spitzen, der das Dahinterliegende leicht abdunkelt und nach oben ausdünnt. Hat das Spiel über dem
  Feuer eigenen Rauch (`FIRE_SMOKE`, `TORCH_SMOKE`), weichen dessen Bilder wie die der Flamme, und der Rauch wird als
  Teil der Flamme gezeichnet: eine schmale Säule, die in den Spitzen beginnt, mit denselben Falten aufsteigt und bis
  zum 2,3-Fachen der Flammenhöhe ausläuft. Anlass (26.12.2026, Leuchtturm): vor hellem Himmel stand der Rauch des
  Spiels als grauer Fleck getrennt über der Flamme, scheinbar mit harter Unterkante. Die Kante war der Horizont:
  dunkler Rauch und blasse Flammenspitzen sieht man vor dem hellen Himmel, vor dem dunkleren Meer nicht. Zum Rand des
  Quaders, durch den der Strahl läuft, dünnt alles aus. Der Rand des Gases ist mindestens einen Schritt breit und die
  Schritte sind von Bildpunkt zu Bildpunkt nur um einen Teil versetzt: so bleibt aus der Nähe kein Streifenmuster.
- **Arten:** Fackel (zerrissene Zunge), Feuer aus Holz (breiter Fuß, mehrere wandernde Zungen; das sind Lagerfeuer und
  Herdfeuer, sie haben dieselben Effekte), Kerze (ruhiger Tropfen mit dunklem Docht und blauem Fuß, der leicht schwankt).
- **Fuß über Feuerschalen:** `FIRE` und `FIRE_HOT` stehen mit dem Fuß dort, wo darunter etwas ist (Strahl vom Emitter
  nach unten, höchstens 60 cm tiefer als sonst). Viele solche Schalen haben keine Kollision; findet der Strahl nichts,
  steht der Fuß 30 cm unter dem Emitter, so tief wie die Partikelbilder reichen. In den Schalen `ORC_FIREPLACE_V3` (Legend of Ahssûn, Dachhalle) setzt
  die Welt den Emitter rund 40 cm über die Platte: die Partikelbilder reichen bis in die Schale, die Flamme als Volumen
  stand mit flachem Fuß eine Handbreit und mehr darüber in der Luft. Bei Lagerfeuern am Boden ändert sich der Fuß um
  höchstens etwa 10 cm (30.12.2026, im Fotolauf angesehen, nicht von einem Menschen gespielt).
- **Wind und Bewegung (1):** Die Flamme neigt sich nach einer Regel mit dem Wind des Wetters und gegen die eigene
  Bewegung; eine flach gewehte Flamme wird kürzer und breiter.
- **Licht:** Höhe und Helligkeit der Flamme folgen dem Flackern ihres eigenen Lichts (`LightGroup::flameFlicker`).
- **Strömung (2):** ein Gitter von 40x56x40 Zellen je Flamme (Fackel 2,4 cm, Lagerfeuer 4,5 cm je Zelle): Transport
  nach Stam, „Stable Fluids“, SIGGRAPH 1999 (doi:10.1145/311535.311548), Auftrieb, Wirbelverstärkung nach Fedkiw, Stam
  und Jensen, „Visual Simulation of Smoke“, SIGGRAPH 2001 (doi:10.1145/383259.383260), 16 Jacobi-Schritte für den
  Druck. Das Gitter trägt neben der Wärme mit, wie weit die Strömung das Gas seit dem Brennstoff zur Seite getragen
  hat. Gezeichnet wird die Flamme von Stufe 1, um diesen Weg versetzt: die Zungen bleiben so fein wie in Stufe 1 (feiner
  als die Zellen), aber die Strömung biegt, verwirbelt und schleppt sie. Bei der Fackel des Helden ersetzt das die
  Regel für Wind und Bewegung: die Flamme zieht hinter der bewegten Hand her und rollt sich ein. Ein Lagerfeuer bleibt
  an seinem Ort, sein Gitter kennt keinen Wind; die Strömung rührt die Flamme nur um, den Wind macht weiter die Regel.
  Schnelle Bewegung zählt nur bis 1,2 m/s; im Sturm übernimmt bei der Fackel wieder die Regel, weil das Gas den Kasten
  verließe.
- **Was Stufe 2 bringt:** im Standbild wenig, in Bewegung das Nachziehen und Einrollen der getragenen Fackel und ein
  unregelmäßigeres Lagerfeuer. Wer nicht mit der Fackel läuft, sieht mit Stufe 1 fast dasselbe.
- **Reichweite:** Fackeln bis 30 m, Lagerfeuer bis 45 m, Kerzen bis 8 m; im letzten Viertel wird auf die
  Original-Bilder überblendet. Höchstens 48 Flammen.
- **Welche Flammen:** die Effekte `TORCH`, `FIRE_MEDIUM`, `FIRE`, `FIRE_HOT` und die Kerzenflamme `FIRE_COMPLETE`.
  Andere Flammeneffekte kommen in den Welten von Gothic 2 und Velaya nicht vor (Namen in den Welt-Archiven gezählt);
  Kamine und Herde benutzen `FIRE`, `FIRE_HOT` und `FIRE_MEDIUM`. Zauber, brennende Figuren, Glut, grünes Feuer, Rauch
  und Funken bleiben, wie sie sind.
- **Durch Fenster:** siehe [windows.md](windows.md): Fenster mit echtem Raum zeigen die Flammen dahinter als Volumen,
  auch bei `realFire=0`.
- **Unverändert:** das Licht der Flammen, „Feuer nur bei Leuten“, Hitzeflimmern, Spielstände, und bei 0 das ganze
  Bild. Unter Wasser und im Pathtracer gibt es die Original-Bilder.
- Code: `common/graphics/realfire.*`, `shader/fire/` (`flame.glsl` das Gas, `fire.frag` der Strahlengang,
  `fire_sim.comp` die Strömung).

**Geprüft** (🤖, Velaya nachts, 3440x1384, RTX 5070 Ti; nicht von einem Menschen gespielt):

- Prüfstand ohne Spiel (derselbe Shader, eine Flamme vor dunklem Grund, mit der Strömungsrechnung): Bildfolgen im
  Abstand von 1/30 s für Fackel, Lagerfeuer und Kerze, Wind, hin und her bewegte Fackel.
- Skriptläufe im Testfenster: Lagerfeuer mit Kessel, Fackel in der Hand, Kerze, je Original, Stufe 1 und Stufe 2, als
  Einzelbild und als Folge aufeinanderfolgender Bilder (0,05 s Spielzeit); kein Absturz. Bilder unter
  `fire-shots/v2/` beim Spiel.
- Flammen durch Fenster: fallengelassene Fackel von innen, Kerze von außen, je vorher und nachher.
- 26.12.2026, Feuerschale auf dem Leuchtturm bei Tag und Abend, Lagerfeuer und Fackel bei Nacht und Tag, Stufe 1 und
  2: kein grauer Fleck, kein Streifenmuster in den Bildern. Sechs Ladevorgänge zu 75 s allein auf der Grafikkarte,
  Stufe 1 und 2, ohne Hänger (siehe Commit).

**Nicht geprüft:** im Spiel mit Laufen und Rennen (der Test dreht und versetzt den Helden ohne Laufanimation), Wind und
Sturm im Spiel (nur im Prüfstand), Tageslicht, Regen, Ausgehen der Feuer bei `fireRadius`, Speichern und Laden mit
eingeschalteter Option, Wasser, TAA/DLSS/FSR, GTX 1660, Gothic 1, Android, andere Mods. Vulkan-Validierung stand nicht
zur Verfügung. **Kosten** (RTX 5070 Ti, 3440x1384, ein Testfenster allein): Mit Lagerfeuer und Fackel im Bild, auch mit der Kamera
mitten im Lagerfeuer, blieb das Bild in Stufe 1 und 2 bei den 60 Bildern je Sekunde der Begrenzung; wie viel Reserve
bleibt, ist damit nicht gemessen. Eine Schätzung durch 21-faches Zeichnen (0,3 ms für das Lagerfeuer aus 2,5 m, 1,3 ms
für die Fackel bildfüllend aus 1,7 m) lief, während andere Testfenster dieselbe Grafikkarte benutzten, und ist nur ein
Anhalt. Die Kosten wachsen mit der Fläche der Flamme im Bild; eine GTX 1660 ist nicht gemessen.

**Absicherung:** Die Zahl der Schritte je Strahl ist fest begrenzt (72, mit Gitter 96, im Fenster 32), auch wenn eine
Rechnung keine Zahl ergibt; Flammen mit unbrauchbaren Werten werden nicht gezeichnet; das Gitter wirft solche Werte
weg. Anlass waren Hänger der Grafikkarte (Xid 109) bei Tests mit mehreren Spielfenstern zugleich; sie traten auch ohne
diese Änderung auf, eine Ursache im Feuer ist nicht belegt.


Geister (`NPC_FLAG_GHOST`) zählen bei „Feuer nur bei Leuten“ nicht mehr als Bewohner. **Nicht getestet.**

## Licht im eigenen Haus (`homeLights`, an) 🤖

In einem Haus, das dem Helden gehört, brennen mit „Feuer nur bei Leuten“ die Lampen und Kerzen von Sonnenuntergang bis
Sonnenaufgang und die Herd- und Kaminfeuer ab 17 Uhr, auch wenn niemand da ist und der Held weit weg ist. Gemalte
Fenster des Hauses gelten nachts als erleuchtet. **Nicht im Spiel geprüft.**

- **Was als eigenes Haus gilt.** Weder Raumzuweisungen noch Besitzerfelder sagen das verlässlich. Deshalb steht je Haus
  ein Eintrag aus Skriptvariable, Wert und Kasten. Eingebaut ist nur Velayas Haus mit dem Turm
  (`MIS_VELAYA_HOUSE` = 2, also nach Thorbens Übergabe).
- **Eingetragene Häuser** stehen als Daten in `scripts/homes/*.homes` (beim Bauen eingebettet), nicht im Programmtext.
- **Weitere Häuser** ohne Programmänderung: in der `Gothic.ini` unter `[HOME]`, oder in der ini einer Mod unter
  `[OPENGOTHIC_HOME]`, eine Zeile je Level. Sie ersetzt den eingebauten Eintrag.

```ini
[OPENGOTHIC_HOME]
VELAYA=MIS_VELAYA_HOUSE 2 64600 2500 -25900 66200 4600 -23500
```

## Lagerfeuer ruhen tags (`campfiresRest`, an) 🤖

Lagerfeuer im Freien ohne Kessel oder Spieß haben von Sonnenaufgang (mit dem Vorlauf der Fackeln) bis Sonnenuntergang
keine Flamme, nur Rauch, schwaches Licht und leises Knistern. **Nicht getestet.**

Feuer mit Pfanne, Spieß, Kessel oder Herd brennen mit „Feuer nur bei Leuten“ nur für jemanden im Umkreis von 10 m.
Kocht oder brät der Held dort, brennt das Feuer und bleibt drei Minuten an. **Nicht getestet.**

Fackeln, Laternen und die volle Flamme der Lagerfeuer kommen erst 45 Minuten nach Sonnenuntergang (`npcTorchDusk`);
bei Sonnenuntergang ist es noch hell. **Nicht getestet.**

Wer arbeitet (Feld, Werkbank), bekommt erst wieder eine Fackel, wenn er 40 s lang die Hände frei hatte: sie kam und
ging sonst mit jedem Arbeitsschritt. **Nicht getestet.**

## Friedensradius (`npcPeaceRadius`, 10 m) 🤖

Menschen greifen Tiere nicht mehr an, die weiter weg sind als der Radius und weder sie noch einen anderen Menschen
angreifen; Begleiter des Helden sind ausgenommen. Seite *Held und Leute → Leute* (dort auch: Blicke, Wege abkürzen). 0 wie im Spiel.
**Nicht getestet.**

Das gilt jetzt für jeden Gebrauchsgegenstand in der Hand, auch den Besen (ein Priester predigte damit; vom Nutzer
gesehen). **Nicht getestet.**

**Bekannte Grenzen:** Ohne zeitliche Glättung (TAA) ist an dünnen Rändern aus der Nähe ein feines Raster der
Schrittversetzung zu sehen. Die Strömung rechnet höchstens 60-mal je Sekunde. Flammen haben keinen eigenen Rauch; Rauch
und Funken sind weiter die Partikel des Spiels.

## Sprinten auf links Umschalt (`sprintLeftShift`, an) 🤖

Sprinten liegt auf der linken Umschalttaste, das Gehen dafür auf der rechten; abschaltbar unter *Bewegung*. **Nicht
getestet.**

Fackeln bei Nacht im Spiel gesehen (vom Nutzer, 26.12.2026): Fellan lief nachts mit Fackel von der Stadt zu Sekobs
Hof und war unterwegs weithin zu verfolgen. Die übrigen Fackelregeln sind damit nicht geprüft.

Höhlen (Fels oder Dach darüber) gelten für Laternen und ruhende Lagerfeuer nicht als freier Himmel: Dort brennt auch bei
Tag, wer bewohnt. Und beim Handeln folgt die Seite des Händlers wieder dem gewählten Reiter. **Nicht getestet.**

Feste Fackeln, Feuer, Lampen und Kerzen mit sichtbarer Flamme haben keinen Linsenschein mehr (weiße Kugeln vor Sagittas
Höhle, vom Nutzer gesehen). Lichter ohne Flamme behalten ihn. **Nicht getestet.**

Nachtrag: Um Fackeln blieb ein farbiger Hof. Jetzt bekommt kein warmes Licht und kein einzeln gesetzter Linsenschein
(außer denen der Tempel) mehr einen Schein; kalte Kristall- und Magielichter behalten ihn. **Nicht getestet.**
\nKaminfeuer (offene Feuerstelle in einem Raum) brennen nur noch, wenn jemand in einem Raum höchstens 10 m entfernt ist;\nwer draußen steht oder vorbeigeht, zählt dafür nicht. **Nicht getestet.**\n
Musikzonen, deren Stück in keiner Datei steht (die große Zone INTRO_INV mit „Leer.sgt“), übernehmen die Musik nicht mehr;
sonst blieb sie nach dem Laden oder Teleportieren dort stumm. **Nicht getestet.**

Nachtrag: Wer im selben Raum wie der Kamin ist, zählt bis 20 m (große Halle auf Onars Hof ging sonst aus), in anderen
Räumen weiter bis 10 m. **Nicht getestet.**

Feuer und Rauch: am 26.12. vom Nutzer im Spiel gesehen („viel besser“).

## Tauchen per Taste

Beim Schwimmen taucht man mit C oder der Sprungtaste. Der steile Blick nach unten taucht nur noch, wenn
`[PATCHES] diveByLook=1` („Tauchen durch Blick“, *Held und Leute → Bewegung*) gesetzt ist. **Nicht getestet.**

Nachtrag: `lampsAtNight` gilt auch für feste Fackeln im Freien; unter Dach und Fels brennen sie weiter. **Nicht getestet.**

Nachtrag: Am Höhleneingang reicht das Licht von draußen jetzt einige Meter weiter hinein. **Nicht getestet.**

## Feuer brennen nach

Feuer, die für jemanden brennen (Lagerfeuer, Fackeln, Lampen, auch in Häusern), brennen noch eine Spielstunde voll
weiter, nachdem der letzte Bewohner tot, bewusstlos oder weg ist. Auch die Tagesruhe (`campfiresRest`) greift in dieser
Stunde nicht; was vorher nur glomm, glimmt weiter. Straßenlampen und Fackelhalter im Freien gehen am Tag trotzdem aus.
Der Zeitpunkt steht im Spielstand. **Nicht getestet.**

## Licht von Zaubern in der Hand (`spellGlow`, an) 🤖

Ein gezogener Zauber, dessen Effekt leuchtet, wirft aus der Hand Licht auf die Umgebung, bei Held und NSCs. Es ist
deutlich schwächer als eine Fackel (Helligkeit wie ein Licht von 2,5 m, ausblendend bei 5 m; Fackel 5 m und 9 m) und
erlischt, wenn der Zauber weggesteckt wird. Die Hand ist dabei wie im Original belegt.

Die Originaldaten (`VISUALFX.DAT`) nennen für einige Handeffekte ein Lichtpreset (Feuer, `AURA`, Rot), stellen dessen
Reichweite für den gezogenen Zauber aber auf 0,001; andere (Eispfeil, Licht, Heilung, Blitz) nennen keines. Diese
Daten bleiben unverändert, das Licht kommt zusätzlich. Die Farbe ist die des Presets, sonst die der Partikel, wenn sie
additiv gezeichnet werden. Rauch- und Schwarmeffekte ohne Preset (z. B. Schwarm, Windfaust, Wasserfaust) leuchten nicht.

Zusammen mit `darkSight`: Das Licht zählt wie jede Lampe. Wer einen leuchtenden Zauber in der Hand hält, wird im
Dunkeln so gesehen wie bei Tag, also wie mit Fackel.

Eine Änderung des Schalters wirkt ab dem nächsten Ziehen des Zaubers. **Nicht getestet** (nur gebaut).

### Glühende Pfeile und Bolzen (gleicher Schalter) 🤖

Ist der Bogen oder die Armbrust gezogen und die aufgelegte Munition glüht, leuchtet sie, bei Held und NSCs; ebenso im
Flug. Das Licht ist schwächer als das eines Zaubers (hell wie ein Licht von 2 m, ausblendend bei 4 m). Mit dem
Wegstecken und mit dem letzten Pfeil erlischt es.

Woran es erkannt wird: an dem Effekt, den die Skripte der Munition geben (`C_ITEM.effect`, z. B. `SPELLFX_FIREARROW`,
`SPELLFX_ARROW`, `SPELLFX_BOLT`). Die Engine hat ihn bisher nicht abgespielt; jetzt erscheinen auch die Partikel
(Flamme, blaues Funkeln) an der Pfeilspitze. Nennt ein Mod keinen Effekt, zählt die Schadensart Feuer, zuletzt ein
Netz wie `ItRw_FireArrow.3ds` (Renovation).

Die Skripte von Gothic II (NdR), Velaya, Golden Gate, Battle of the Kings 3, Archolos (Feuerpfeil, Zauberpfeil,
Zauberbolzen), Nature of Animals und Odyssee (dazu u. a. Feuer-, Spreng- und Eispfeile) nennen solche Effekte.

**Nicht getestet.**

## Fackel im Kampf

`[PATCHES] torchInFight` (an): Beim Ziehen einer Einhandwaffe behält der Held die Fackel in der linken Hand. Mit
Zweihandwaffe, Bogen, Armbrust, Fäusten, Zauber oder Schild fällt sie wie im Original. **Nicht getestet.**

Eine liegende Fackel hat ihr Licht jetzt eine Handbreit über dem Boden (vorher im Boden: kein Schein). **Nicht getestet.**

Geister tragen keine Fackeln mehr, und der Friedensradius gilt nicht für Kämpfe von oder gegen Geister und Orks.
**Nicht getestet.**

Rundumschläge treffen keine Geister mehr, außer sie greifen den Helden an. **Nicht getestet.**

## Keine Bäume und Felsen mehr hochlaufen 🤖

Der Held kam Baumstämme und Felsblöcke hinauf, vor allem rückwärts. Die Hanggrenze galt nur für die Landschaft: der
Bodenstrahl liefert für aufgestellte Objekte keine Flächennormale, also wurde jeder Schritt unter der Stufenhöhe
(60 cm) angenommen, egal wie steil. Jetzt bleibt der Held stehen, wenn der Boden auf einem Objekt steiler ansteigt als
50° (die Grenze des Skripts) und 20 cm weiter noch immer steil ansteigt. Treppen bleiben begehbar, weil hinter der
Kante die flache Stufe kommt. Das gilt nur für den Helden und in alle Richtungen. Er bleibt außerdem nur stehen, wenn das Objekt innerhalb von 1,5 m in Laufrichtung mehr als 110 cm über die Füße aufragt: Steinhaufen,
Trittsteine, umgestürzte Stämme und Feuerstellen auf den Wegen bleiben begehbar. Die erste Fassung ohne diese Höhe
versperrte sie. Geprüft in einem Testprogramm, das alle Wege der Welt von Velaya in beide Richtungen abläuft,
**nicht von einem Menschen getestet**.

## Klettern unter einem Vorsprung 🤖

Unter einem Gesims (am Kloster von Velaya) sprang der Held nur in die Luft oder blieb stehen, obwohl die Kante in
Reichweite war: `tryJump` hebt ihn zur Probe senkrecht auf Kantenhöhe, und dabei stößt er an den Vorsprung. Das Verhalten
ist dasselbe wie in OpenGothic selbst. Jetzt nimmt der Held in diesem Fall bis zu 50 cm Abstand und springt von dort an
dieselbe Kante; der Rückschritt geschieht ohne Animation. Geprüft in einem Testprogramm am gespeicherten Ort, **nicht
von einem Menschen getestet**. Ob das Original dort klettern lässt, ist nicht geprüft.


Klostermauer am 26.12. vom Nutzer im Spiel gesehen: „kloster geht“.

## Klettern an eine zurückgeneigte Wand 🤖

Vom Schiff aus (Velaya, Ende der Planke) kam der Held nicht mehr auf den Felsabsatz: `tryJump` sucht die Kante 55 cm vor
dem Helden. Dort trifft die Probe die schräge Felswand unter der Kante (etwa 65° steil, nicht begehbar) und lehnt ab,
obwohl die ebene Kante etwa 1 m voraus in Greifhöhe liegt. Jetzt folgt die Suche einer solchen Wand bis 110 cm weit.
Die Bedingungen sind: Die Wand ist steiler als 60°, steigt ohne Lücke an, endet in einer begehbaren Fläche, und diese
liegt zu hoch für den bloßen Schritt. Der zusätzliche Weg nach vorn verteilt sich auf die Kletteranimation. Nur für den
Helden.

Geprüft mit Skripteingaben am gespeicherten Ort: Vorher fiel der Held beim Sprung vom Planken-Ende ins Wasser, jetzt
steht er auf der Kante. Ein Vergleich im Umkreis von 30 m (Raster von 60 cm, 16 Richtungen, nur begehbare Standorte)
ergab zwei zusätzliche Kletterstellungen, beide am selben Fleck an einer Felsstufe. **Nicht von einem Menschen
getestet.** Nicht geprüft: Kanten über 2 m, die erst im Hochspringen gegriffen werden, und andere Welten. Dass das
Original an dieser Stelle klettern lässt, stammt aus der Meldung eines Spielers. Wie das Original die Kante sucht, ist
nicht bekannt, die Grenzen (60°, 110 cm) sind selbst gewählt.

## Nicht unter die Welt fallen 🤖

Beim Klettern aufs Klosterdach fiel der Held unter die Texturen. Der Sturz selbst ließ sich im Testprogramm nicht
nachstellen. Geschlossen sind zwei Lücken, die auch OpenGothic selbst hat: Ein Körper, der schon in einer Wand steckt,
geht nicht mehr durch sie hindurch (nur noch heraus), und die Positionskorrektur nach dem Klettern setzt den Helden
nicht mehr hinter eine Wand oder tief nach unten. Der Rückschritt unter Vorsprüngen verlangt jetzt freien Weg.
Als Netz für alle anderen Ursachen: Hat der Held 2,5 s lang keinen Boden unter sich (beim Fallen, oder im Wasser unter
dem Gelände), kommt er an den letzten sicheren Standort zurück; im Log steht dann `hero below the world at ...`.
**Nicht von einem Menschen getestet.**


Am 26.12. vom Nutzer im Spiel gesehen (Angriffstasten): „es kämpft sich besser“.
## Quest-Gegenstände im Logbuch (`questNeeds`, aus) 🤖

Öffnet man eine laufende Quest, steht unter den Einträgen, was noch zu bringen ist, zum Beispiel „Noch zu besorgen:
Wolfsfell 1 von 3“. Drei Stufen (*Mod-Optionen → Spielhilfen und Inventar → Anzeige*): aus, *nur Erwähntes*, *alles*.

- Die Angaben kommen aus den kompilierten Skripten, für jeden Mod. Die Bedingungs- und Antwortfunktionen der Dialoge
  werden von einem eigenen Interpreter durchlaufen, der nichts schreibt und keine Aktion ausführt
  (`common/game/questneeds.cpp`).
- Eine Zeile erscheint nur, wenn ein Zweig mit den Gegenständen die Quest voranbringt (Abschluss, Abgabe oder neuer
  Eintrag) und kein Zweig ohne sie dasselbe tut, und wenn der Dialog bis auf die Gegenstände jetzt möglich ist. Dauerhafte
  Angebote (Händler, Lehrer) zählen nur, wenn sie die Quest abschließen oder die Gegenstände abnehmen. Der Dialog, der die
  Quest vergibt, zählt nicht. Was der Interpreter nicht verfolgen kann, ergibt nichts.
- 🤖 **Abgabe ohne Logbucheintrag:** Manche Abgabe schreibt nichts ins Logbuch und nennt die Quest nirgends (Velaya:
  Werkzeug für Thorben, Quest „Hausbau“). Sie zählt trotzdem, wenn der Dialog alles Verlangte abnimmt, selbst kein
  Logbuch schreibt und ein früheres Gespräch mit derselben Person voraussetzt, das zu genau dieser Quest geschrieben
  hat. Dauerhafte Angebote zählen so nie. Außerdem gilt für `Npc_IsPlayer` jetzt die Antwort statt „offen“: Abgaben mit
  vier und mehr Gegenständen wurden vorher als zu verzweigt verworfen (Velaya: „Der Trommler“, „Heiltrank gegen die
  Blattern“). Offline gegen die Skripte von Velaya und Gothic II verglichen: nur Zeilen hinzugekommen, keine
  weggefallen. Vom Nutzer im Spiel gesehen (30.12.): die Markierung für Thorbens Werkzeug klappt; die übrigen
  neuen Zeilen sind nicht gesehen.
- *nur Erwähntes*: Der Name des Gegenstands (Mehrzahlendungen und Umlaute egal) steht in einem Eintrag dieser Quest oder
  in einem gehörten Dialog, der sie betrifft. „Feuerrune“ gilt dabei nicht als „Jacks Rune“. „Mana Elixier“ zählt auch
  als „Manaelixiere“, ein Name aus mehreren Wörtern auch, wenn alle längeren davon in einer Zeile stehen.
- 🤖 Eine Funktion, die viele Quests auf einmal abschließt (Velaya: `B_CloseTopics_Velaya`), zählt für keine davon als
  Gespräch über die Quest. Vorher galten die Zeilen fast aller gehörten Dialoge für fast jede Quest.
- Mit „oder“ verbundene Gegenstände sind Alternativen; mehrere Zeilen sind verschiedene Abgaben.
- Grenzen: nur Gegenstände, nicht Gegner oder Gespräche; nur was Dialoge verlangen, nicht Truhen, Mobs oder Auslöser.
  Ein Eintrag, den eine andere Quest nebenbei bei einer Quest hinterlässt, kann deren Gegenstände dort mit anzeigen
  (Velaya: „Bessere Preise“).
- Geprüft offline mit den Skripten von Velaya und Gothic II und einem Spielstand, Stichproben gegen die Skripte.
  **Nicht im Spiel gesehen, nicht von einem Menschen getestet.**

## Sammelbildschirm (`allView`, aus) 🤖

*Mod-Optionen → Spielhilfen und Inventar → Sammelbildschirm* oder `[PATCHES] allView=1`. Die Tasten für Inventar (Tab), Charakter (B) und Logbuch (L) öffnen dann statt
deren Fenstern einen gemeinsamen Bildschirm mit vier Feldern: Inventar, Logbuch, Charakter, Handwerk. Bei breitem Bild
stehen alle nebeneinander, sonst so viele, wie lesbar passen; die Leiste oben wechselt. Aus: alles wie vorher.

- **Bedienung:** Links/Rechts oder die Reiter oben wechseln das Feld, die drei Tasten springen dorthin (ein zweites
  Mal schließt), Q/E wechseln den Filter des Felds, Hoch/Runter wählen, Enter benutzt oder legt an, Bild auf/ab liest
  weiter, Esc oder rechte Maustaste außerhalb des Inventars schließen. Maus: Klick wählt, zweiter Klick auf einen
  Gegenstand legt ihn an oder benutzt ihn, Mausrad scrollt.
- 🤖 **Essen und Trinken mit der Maus:** linke Taste auf Essen oder Trank etwa 0,6 s halten, ein Balken füllt sich.
  Früher loslassen oder wegziehen bricht ab; ein einzelner Klick wählt nur.
- 🤖 **Ablegen:** rechte Taste auf einem angelegten Gegenstand legt ihn ab (auszieht), auf jedem anderen legt sie
  beim Loslassen ein Stück vor die Füße, wie das Fallenlassen im Inventar des Spiels. Bei einem Stapel stellt das
  Mausrad mit gedrückter Taste die Anzahl ein; woanders loslassen bricht ab. **Quest-Gegenstände**
  (`ITM_MISSION`) bleiben beim Helden, anders als im klassischen Inventar. Ist gerade nichts möglich (in der Luft, an
  einer Station, bewusstlos), steht das unten. Tasten: Entf legt ab (mit Umschalt den ganzen Stapel).
- 🤖 **Stapel:** Gleiches liegt wie im Spiel in einem Feld mit Anzahl (angelegte Stücke einzeln). X oder die mittlere
  Taste teilt einen Stapel in zwei Hälften und fügt ihn wieder zusammen. Das ist nur eine Ansicht dieses Bildschirms:
  Inventar und Spielstand ändern sich nicht, beim Schließen ist sie vergessen.
- **Maus-Neuerungen noch nie im Spiel gelaufen:** übersetzt, weder in einem Testlauf noch von einem Menschen
  ausprobiert.
- **Spiel wartet** (`allViewPause`, an): solange der Bildschirm offen ist, steht das Spiel. Angelegt wird sofort;
  was eine Handlung in der Welt braucht (Schrift, Fackel, Werkzeug), schließt den Bildschirm und wird dann benutzt.
- **Essen und Trinken:** Essen und Tränke (Kategorie Nahrung oder Trank) lassen den Bildschirm offen. Die Wirkung tritt
  sofort ein (Funktion des Gegenstands), der Gegenstand wird verbraucht, wenn seine Animation das vorsieht
  (`DEF_DESTROY_ITEM`). Die Animation spielt nur das Bild im Feld „Charakter“, nach der Uhr des Bildschirms; in der
  Welt rührt sich der Held nicht, und die Trinkgeräusche der Animation fehlen. Mit `allViewPause=0` handelt der Held
  selbst wie beim klassischen Inventar, der Bildschirm bleibt offen und das Bild zeigt ihn. Bei gezogener Waffe steckt
  dann der erste Druck nur die Waffe weg, erst der zweite trinkt. Bei wartendem Spiel bleibt die Waffe in der Hand.
- 🤖 **Öffnen:** Beutel, Pakete, Muscheln, gefüllte Fische, Lernbücher und Steintafeln (Gegenstände mit der Animation
  `MAPSEALED`, ohne Ausrüstung, Essen und Trank) lassen den Bildschirm ebenfalls offen (zweiter Klick oder Enter). Die
  Funktion des Gegenstands läuft sofort, der Inhalt liegt danach im Inventar, und das Bild im Feld „Charakter“ zeigt
  das Öffnen. Ausnahme: Ruft die Funktion (oder eine, die sie aufruft) ein Fenster auf oder etwas, das die Welt braucht
  (Schrift, Video, Kapitel, Figur oder Gegenstand in der Welt, Dialogzeile, Teleport, neue Routine), gilt der alte Weg
  mit geschlossenem Bildschirm. In Gothic II und Velaya sind das genau die drei versiegelten Briefe (Vatras, Saturas).
  Alles andere mit Funktion bleibt beim Alten: Schriften und Karten (`MAP`), Instrumente, Besen und Bürste,
  Sumpfkraut und die Trophäe mit Essbewegung (`ITAT_STING`). Ein Kommentar des Helden aus der Funktion kommt erst nach dem Schließen.
- 🤖 **Bild während der Pause:** Ohne neue Eingabe wurde bei stehender Welt kein neues Bild gezeichnet, die Figur blieb
  am Anfang ihrer Bewegung stehen (aus dem Quelltext geschlossen). Sie wird jetzt laufend neu gezeichnet. Sichtbar ist
  sie nur, wenn das Feld „Charakter“ neben dem Inventar Platz hat.
- **Zifferntasten:** im Bildschirm belegen sie nur die Schnellplätze; benutzt wird damit erst im Spiel, mit der
  Animation in der Welt.
- **Öffnen und Bild während der Pause:** gebaut, **nicht im Spiel getestet**.
- **Balken:** Lebensenergie und Mana stehen mit den Balken des Spiels und Zahlen unten im Bildschirm. Ist im Inventar
  ein Trank oder Essen gewählt, zeigt ein hellerer Abschnitt, wie viel er bringt, mit Zahl; bei Tränken, die das
  Maximum heben, auch den Zuwachs. Die Werte stammen aus einem Trockenlauf der Funktion des Gegenstands (wie
  `learnPreview`). Ist die Menge zufällig oder die Funktion nicht vollständig nachvollziehbar, wird nichts angezeigt.
  Heilung, die erst nach und nach kommt, ist nicht berücksichtigt.
- **Aussehen:** Texturen und Schriften des Spiels zur Laufzeit (`INV_SLOT`, `INV_BACK`, `font_old_*`), Mod-Texturen
  gleichen Namens gelten. Größe nach `interfaceSize` und `inventoryScale`. Keine neuen Bilder. Texte deutsch und
  englisch.
- **Logbuch:** unter jeder laufenden Quest, was noch zu bringen ist (wie `questNeeds`; ist es aus, gilt hier *nur
  Erwähntes*).
- 🤖 **Ganze Geschichte jeder Quest:** unter der Liste steht der Text der gewählten Quest mit allen Einträgen, durch
  Abstand und Strich getrennt, lange Texte umbrochen. Er scrollt stufenlos bis zum ältesten Eintrag: Mausrad über dem
  Text, Bild auf/ab, Pos1/Ende oder den Rollbalken ziehen. Vorher gab es nur Mausrad und Bild auf/ab in Zeilen, ohne
  Anzeige der Stelle. Die Liste gibt ungenutzte Höhe an den Text ab.
- 🤖 **Reihenfolge** (`journalOldestFirst`, aus): Knöpfe *Neues zuerst* / *Altes zuerst* oder Taste **R**, gemerkt.
  Die Einträge bleiben bei ihrer Quest. *Neues zuerst* (wie bisher): die Quest mit dem jüngsten Eintrag steht oben, ihr
  jüngster Eintrag auch. *Altes zuerst*: beides umgekehrt, Liste und Text öffnen am unteren, also neuesten Ende.
- 🤖 **Spieltag und Uhrzeit:** jeder ab jetzt geschriebene Eintrag trägt sie (Tag gezählt wie im Logbuch des Spiels).
  Sie stehen in einem eigenen Eintrag des Spielstands (`game/questtimes`): alte Spielstände laden, ältere Versionen
  übergehen ihn (speichern sie neu, sind die Zeiten weg). Einträge von vorher haben **keine** Zeit; ihre Reihenfolge
  in der Quest bleibt, die Quests ohne Zeit folgen hinter denen mit Zeit in der Reihenfolge des Spiel-Logbuchs (mit
  `orderedLog`: nach dem letzten Eintrag, sonst nach dem Anlegen). Seiten, die eine Mod beim Öffnen neu schreibt
  (Bestiarium, Steckbriefe), haben ebenfalls keine Zeit. Das klassische Logbuch ist unverändert: es schneidet nichts
  ab und zeigt keine Zeiten.
- 🤖 **Gamepad im Logbuch:** Steuerkreuz wählt, A/B bestätigen und schließen, X dreht die Reihenfolge, Y wechselt den
  Filter, rechter Stick links/rechts liest seitenweise. **Mit keinem Gerät ausprobiert.**
- Reihenfolge, Zeiten, Speichern und Laden wurden in geskripteten Testläufen mit Bildschirmfotos geprüft, **nicht von
  einem Menschen**; Tasten und Maus wurden dabei in den Bildschirm eingespeist, nicht gedrückt.
- **Handwerk, nur Anzeige:** hergestellt wird wie im Spiel an der Station. Die Rezepte kommen aus den kompilierten
  Dialogen des Helden (Bedingung: Station und Talent; Funktion: Zutaten und Ergebnis), in Gothic II Tränke, Runen und
  das Schleifen von Waffen. Kochen und die Schritte an Esse, Amboss und Wassertrog stehen nur in Animationen; sie
  werden aus den Stationen der geladenen Welt und den Ereignissen der Animationen gelesen, ohne Talent und ohne
  Mengen. **Nicht abgeleitet:** Rezepte von Mods mit eigenen Handwerksmenüs, Gebete an Schreinen und Götzen
  (bewusst ausgelassen).
- **Grenzen:** vor allem Maus und Tastatur; Gamepad (nur die Grundtasten) und Touch bedienen ihn eingeschränkt. Eigene Inventar- und
  Statusfenster von Mods (Skriptbibliotheken) erscheinen hier nicht.
- **Nicht angesehen:** die Logbuchfarben.
- **Charakter:** im Feld „Charakter“ steht der Held, wie er gerade ist, mit Rüstung, Kopf und getragenen Waffen.
  Drehen mit Q/E (Feld gewählt) oder mit gedrückter linker Maustaste.
- **Farben im Logbuch:** Überschriften groß und kupferrot, Quests mit ungelesenen Einträgen in `logColor`, gelesene
  weiß.
- **Quest markieren:** im Logbuch eine laufende Quest mit Enter, Leertaste oder Klick auf das Kästchen markieren.
  Im Inventar sind ihre Gegenstände dann umrandet: **gold** mit Anzahl (z. B. 1/2), wenn die Dialog-Skripte sie
  verlangen. Was fehlt, steht darunter, und
  Rezepte, die es herstellen, sind mit „Quest“ gekennzeichnet. Die Angaben sind wie bei `questNeeds` aus den Skripten
  abgeleitet und können unvollständig sein. Markierungen stehen im Spielstand.
- 🤖 **Vermutungen** (`[PATCHES] questGuess`, aus, nur in der `Gothic.ini`): mit `questGuess=1` wird zusätzlich **blau
  mit „?“** markiert, was nur dem Namen nach in Einträgen oder gehörten Zeilen vorkommt, und nur bei Quests, zu denen
  die Skripte nichts verlangen. Aus, weil das auch nach strengerem Wortvergleich meist falsch lag (in einem
  Velaya-Spielstand etwa Zutaten, die längst abgegeben waren, „Wasser“, „Licht“, „Pech“).

- **Stand:** in skriptgesteuerten Läufen mit Gothic II und Velaya bei 3440x1384 und (nur Oberfläche) 1920x1080
  angesehen: Felder, Filter, Ablegen einer Waffe, Benutzen eines Tranks, Rezepte, Stationsschritte Herd, Pfanne und
  Schmiedefeuer. Amboss, Wassertrog und Schleifstein geben aus den Animationen keine Schritte. Maus nicht geprüft.
  **Nicht von einem Menschen getestet.**

## Schnellplätze (`numberSlots`, aus) 🤖

*Mod-Optionen → Spielhilfen und Inventar → Sammelbildschirm* oder `[PATCHES] numberSlots=1`. Gegenstände liegen auf den Tasten 1 bis 0: im
Sammelbildschirm (Feld Inventar) die Zahl drücken, im klassischen Inventar **Umschalt** und Zahl; dieselbe Zahl noch
einmal nimmt ihn herunter. Im Spiel erscheinen die belegten Plätze klein unten in der Mitte.

- **Tasten:** ohne Schnellplatz ziehen 1 die Nahkampf-, 2 die Fernkampfwaffe und 3 bis 0 die Zauber; Mods können
  jede Taste abfragen. Ein **belegter** Platz übernimmt seine Taste (auch vor den Mods), ein leerer lässt sie wie sie
  ist. Ist der Gegenstand verbraucht, gilt wieder die alte Funktion. Was ersetzt wird, steht unter dem Inventar; eigene
  Tastenbelegungen von Mods kann das Spiel nicht erkennen.
- **Wirkung:** Waffe: anlegen und ziehen, mit einem Druck. Rune und Spruchrolle: in einen Zauberplatz legen und
  ziehen. Trank, Essen, Schrift, Fackel: benutzen.
- Stehen im Spielstand; alte Spielstände laden ohne sie.

## Meldung „Gegenstände beisammen“ (`questReady`, aus) 🤖

**Kompiliert, noch nie im Spiel gelaufen.** Sobald alles im Inventar ist, was eine laufende Quest verlangt, erscheint einmal eine Meldung wie beim neuen
Logbucheintrag, mit demselben Ton. Ohne den Sammelbildschirm nutzbar.

- Gemeldet wird nur, was die Dialog-Skripte verlangen (nie Vermutetes), und bei `questNeeds` unter „alles“ nur,
  wenn alle diese Gegenstände schon erwähnt wurden.
- Es heißt nicht, dass die Quest damit erfüllt ist: die Auswertung sieht Gegenstände, nicht Gegner, Orte oder
  Gespräche, und kann einen Bedarf übersehen.
- **Einmal je Quest**, auch wenn man die Gegenstände verkauft und neu sammelt; im Spielstand gemerkt. In einem alten
  Spielstand kommt die Meldung für schon Gesammeltes einmal nach dem Laden.

## Hechtsprung ins Wasser (`headerDive`, an) 🤖

Endet ein Sprung oder Sturz in tiefem Wasser, geht der Held kopfüber hinein, auch ohne Akrobatik, in einer Bewegung ab
dem Absprung: er kippt nach vorn und streckt sich mit den Armen voraus (Absprung-Clip des Akrobatik-Sets), bleibt so,
kippt beim Fallen weiter und taucht so ein. Weite und Höhe bleiben die des normalen Sprungs: für die Bewegung wird dessen
Clip gelesen, gezeigt wird der andere. Im Wasser gleitet er 1,4 s (ohne Steuerung), beginnt dabei zu schwimmen und kommt
wieder hoch; weiter tauchen wie sonst mit C. Ausgelöst wird nur, wenn die berechnete Bahn frei ist, das Wasser mindestens
etwa 2 m tief ist und davor tief bleibt. Gothic 2; Schalter auf der Seite „Comfort“. Die Vorhersage ist in einem
Testprogramm mit der Welt von Velaya geprüft, das Aussehen **nicht, und nichts von einem Menschen getestet**.


Die Grenze für beides ist jetzt 50 m wie `SPAWN_REMOVERANGE` in Gothics `SystemPack.ini` (vorher 60 m).

## Gezeichnete Karten (`generatedMap`, aus) 🤖

*Mod-Optionen → Spielhilfen und Inventar → Komfort → Karten → Gezeichnet* oder `[PATCHES] generatedMap=1`. Beim Öffnen einer Welt- oder Stadtkarte zeigt
das Spiel statt des gemalten Bildes eine Karte, die es aus der geladenen Welt selbst zeichnet: Pergament, Küstenlinien
mit Uferlinien im Wasser, Hügelschraffen und Bergzeichen, Baumzeichen, Dächer als Grundrisse, Wege, Windrose. Alle
Zeichen sind berechnet, es werden keine fremden Bilder verwendet.

- **Woher die Angaben kommen:** Höhen und Ufer aus dem Weltnetz; Gebäude aus den Dachtexturen, Wege aus den Pfad- und
  Pflastertexturen, Wald aus den Baumobjekten und den Laubflächen des Weltnetzes.
- **Ausschnitt:** Eine Weltkarte zeigt die ganze begehbare Welt: alle zusammenhängenden Teile des Wegnetzes mit etwas
  Rand. Die Koordinaten des Kartengegenstands zählen dabei nicht, denn Mods mit eigener oder erweiterter Welt
  (Odyssee) behalten oft die des Originals. Eine Stadtkarte (`…_City`) zeigt den Ausschnitt ihres Gegenstands. Der Held
  steht immer passend zum gezeigten Ausschnitt.
- **Zoom und Verschieben:** Mausrad oder Bild auf / Bild ab; der erste Schritt hinein geht zum Helden. Verschieben mit
  gedrückter linker Maustaste, den Pfeiltasten oder den Lauftasten. Pos1 zeigt wieder alles. Beim Heranzoomen werden
  die sichtbaren Teile feiner neu gezeichnet (Kacheln, in einem eigenen Thread, je etwa 0,15 s); bis dahin
  steht das vergrößerte Gesamtbild da. Nur mit Maus und Tastatur, nicht für Touch und Gamepad.
- **Original bleibt:** bei Karten mit eigenen Eintragungen (Schatzkarte, Questkarten wie Schrein, Höhlen, Ornamente,
  Trollzacken), bei Karten einer anderen als der geladenen Welt, in Welten, die überwiegend unter einer Decke liegen
  (z. B. Dracheninsel), und bei Karten, die ein Mod per Skriptbibliothek selbst zeichnet (Archolos). Ersetzt werden
  `Map_NewWorld`, `Map_NewWorld_City`, `Map_OldWorld`, `Map_AddonWorld`, `Map_World`, `Map_World_Orc` und
  `Map_<Weltname>` (auch `_City`).
- **Kosten:** beim Laden der Welt etwa 10 ms in einem eigenen Thread und einige MB; das erste Öffnen einer Karte
  zeichnet sie in unter einer Sekunde. Sie liegt danach als `cache/map-*.png` im Arbeitsordner neben den Spielständen.
- **Nebenbei behoben:** Auf den Karten von Velaya fehlte die Markierung des Helden, weil die Welt als `Velaya.zen`
  geladen und mit `velaya.zen` verglichen wurde. Das gilt unabhängig vom Schalter.

Geprüft: Die Zeichnung außerhalb des Spiels für Velaya (Welt und Stadt), Odyssees Khorinis, Minental und Jharkendar
angesehen, dazu zwei benachbarte Kacheln auf ihre Naht. Conrad hat die erste Fassung am 26.12.2026 in Odyssee gesehen
(Karte anders, Welt abgeschnitten). **Noch nicht im Spiel gesehen:** ganze Welt, Zoom und Verschieben.

## Verstecken im Dunkeln (`darkSight`, aus)

KI-erstellt, die Rechnung mit einem Offline-Test geprüft, im Spiel noch nie gesehen und von keinem Menschen getestet.

*Mod-Optionen → Held und Leute → Leute*: Stärke in Prozent, 0 wie im Spiel. Mods können
den Wert festlegen, siehe [mod-force.md](mod-force.md), etwa `OG_Force("darkSight",100);` für einen Nachtangriff.

Wie hell es dort ist, wo jemand steht, rechnet `World::lightAt` (`common/world/lightestimate.cpp`), von 0 (dunkel)
bis 1 (wie am Tag):

- Himmel: Sonnenstand; nachts Mondphase, Höhe des Mondes und Wolken. Vollmond klar etwa 0,34, Neumond 0,08.
- Räume zählen am Tag mit 55 % des Himmels. Unter Dächern und in Höhlen bleibt fast nichts, an Höhleneingängen und
  unter Bögen ein Teil.
- Lampen, Feuer, Fackeln und Lichtzauber in der Nähe, soweit keine Wand dazwischen ist. Wer selbst eine Fackel trägt,
  ist voll beleuchtet. Beleuchtete Fenster werfen in der Engine kein Licht.

Ab 0,5 gilt die Sichtweite des Spiels. Darunter sinkt sie bis auf 20 % bei Menschen, 45 % bei Orks, 60 % bei Tieren
und Ungeheuern. Wer aus dem Hellen ins Dunkle schaut, sieht noch bis zu 30 % (Orks 20 %, Tiere 10 %) schlechter. Wer
schleicht, gewinnt in voller Dunkelheit weitere 35 %. Näher als 4 m wird man immer gesehen.

Betroffen sind nur das Bemerken von Gegnern (`PERC_ASSESSENEMY`, `Npc_GetNextTarget`, `PERC_ASSESSPLAYER` von
Feinden) und von Diebstahl und fremden Truhen (`PERC_ASSESSTHEFT`, `PERC_ASSESSUSEMOB`). Wer jemanden schon als Ziel
hat, verliert ihn nicht. Begleiter des Helden, Gespräche, das Ansprechen durch Freunde und `Npc_CanSeeNpc` der Skripte
bleiben, wie sie sind. Hören und Riechen bleiben auch. **Wer riechen kann, bemerkt einen Feind deshalb weiter auf die
volle Sichtweite**. In den Skripten von Gothic II NdR (an `GOTHIC.DAT` nachgesehen) haben Menschen und Orks nur
Hören und Sehen, für sie wirkt der Schalter. Fast alle Tiere und Ungeheuer haben auch den Geruchssinn, für sie ändert
sich nichts; der Wert von 60 % greift nur bei Mods, die ihnen den Geruchssinn nicht geben.

Beim Schleichen zeigt ein Balken unten in der Mitte, auf welchen Anteil der Sichtweite ein Mensch den Helden gerade
sehen würde: voll wie am Tag, kurz im Dunkeln.

Das Licht einer Figur wird höchstens alle 0,3 s neu bestimmt.

## Feuer brennt (`fireDamage`, aus)

KI-erstellt, die Regeln mit einem Offline-Test geprüft, im Spiel noch nie gesehen und von keinem Menschen getestet.

*Mod-Optionen → Licht, Feuer und Nacht → Feuer*. Mods können den Schalter festlegen, siehe [mod-force.md](mod-force.md)
(`fireDamage=1` unter `[OPENGOTHIC_FORCE]`).

Wer in Flammen steht oder hindurchläuft, verliert alle 0,5 s bis zu 10 Lebenspunkte, abzüglich seines Feuerschutzes
(`PROT_FIRE`; wer immun ist, nimmt nichts). Dazu kommen der Brandeffekt des Spiels (`VOB_MAGICBURN`) und ein Schrei.

- Es brennen die Flammen-Partikel der Welt: `FIRE`, `FIRE_HOT`, `FIRE_SWAMP`, `FIREFLOOR`, `CAMPFIRE…` und jeder
  Effekt, dessen Name mit `FIRE` beginnt oder `BURN` enthält; auch solche, die ein Skript gesetzt hat. Größere
  Effekte reichen weiter. Rauch, Funken, Kerzen, kleine Flammen (`FIRE_MEDIUM`), Fackeln, Waffen und Zauber zählen
  nicht. Ein mit `Wld_PlayEffect` abgespielter Effekt zählt nicht, für ein brennendes Haus braucht die Mod
  Partikel-Objekte in der Welt.
- Nur solange das Feuer brennt: ein ruhendes (`campfiresRest`) oder verlassenes (`fireRadius`) Feuer tut nichts.
- Der Held brennt, außer er benutzt gerade etwas (Kochen, Braten), sitzt, liegt oder spricht.
- Andere brennen nur, während sie kämpfen (Kampfzustand oder gezogene Waffe). Tagesabläufe am Feuer verletzen nie.
- Menschen außer dem Helden werden bewusstlos statt zu sterben, damit kein Quest am Feuer endet. Der Held und Tiere
  können sterben.
- Das Wegenetz umgeht Flammen nicht.

Schadenszonen der Welt (`oCTouchDamage`) sind davon unabhängig. In dieser Engine *erhöhen* sie die Lebenspunkte
(`TouchDamage::takeDamage`, ein Fehler im Bestand, hier nicht geändert).

Kopfsprung am 27.12. vom Nutzer im Spiel gesehen: „Kopfsprung funktioniert“.

## Dauerschuss mit Bogen und Armbrust

`[PATCHES] holdToShoot` (an; *Mod-Optionen → Held und Leute → Bogen und Armbrust*, beide Starter). Klassische
Steuerung: mit der Maus (Aktionstaste) zielen, Pfeil-hoch bzw. W gehalten schießt Pfeil um Pfeil. Freies Zielen mit
der Gothic-2-Maussteuerung: Parieren gehalten und Aktion gehalten schießt weiter. Noch von keinem Menschen erprobt.

Zauber ebenso: Solange die Zaubertaste gehalten bleibt, folgt auf jeden gewirkten Zauber der nächste, bis das Mana
reicht oder man loslässt. Teleportrunen werden nicht wiederholt. **Nicht getestet.**

## Geräusche aus Räumen und unter der Erde

`[PATCHES] soundRooms` (an; `0` stellt das alte Verhalten her). Liegen Klangquelle und Ohr auf zwei Seiten – nur eines
von beiden in einem Raum der Welt, oder eine Decke zwischen ihren Höhen – und sieht weder die Kamera noch der Held die
Quelle, bleibt ein Zehntel der Lautstärke. Das gilt auch für Geräusche, die die Welt selbst nie dämpft
(`sndObstruction` aus, z. B. alle Gruft-Geräusche hinter Onars Hof). Ausgenommen sind Gesprächsstimmen, Quellen mit
mehr als 40 m Reichweite (Küste, Höhenwind) und alles dichter als 3 m beim Helden. Ohne Fenster an den Objekten von
NEWWORLD gerechnet, im Spiel noch nicht gehört.

## Geräusche an bewegten Objekten

Ein Geräusch-Vob, das an einem Mover hängt, wandert jetzt mit ihm (ohne Schalter; Fehlerkorrektur). Vorher blieb es am
Ladeort. Velaya beseitigt so das Fliegensummen in Sekobs Haus: Im Gespräch, in dem man Onar Sekobs Tod meldet, fährt
der Mover `MUECKEN_EX_SEKOB` das Geräusch 11 m unter das Haus, außer Hörweite (800). Ebenso `KILL_FLIES_DEXTER`.
Gebaut, **nicht im Spiel gehört**.

Trigger auf ein Geräusch-Vob wirken jetzt auch dann, wenn ein anderes Weltobjekt denselben Namen trägt, und der so
geschaltete Zustand steht im Spielstand (vorher war nach dem Laden wieder alles wie in der Weltdatei). Ein Eintrag je
geschaltetem Geräusch, ältere Spielstände laden unverändert. **Nicht getestet.**

## Vorschau beim Lehrer (`learnPreview`, an) 🤖

`[PATCHES] learnPreview` (beide Starter; *Mod-Optionen → Spielhilfen und Inventar → Komfort*). Unter jeder Dialogwahl, die Lernpunkte kostet,
steht eine zweite Zeile: alter und neuer Wert, Kosten in Lernpunkten (und Gold) und was übrig bleibt, oder dass es
nicht reicht. Nach dem Lernen erscheint oben eine Zeile mit neuem Wert und übrigen Lernpunkten.

Die Zahlen stammen aus den Skripten der Mod selbst (`common/game/learnpreview.cpp`): die Funktion der Wahl wird in
einem eigenen Interpreter trocken ausgeführt, alle Schreibzugriffe gehen in eine Kopie. Damit gelten die Schwellen
und Grenzen der jeweiligen Mod. Lässt sich eine Funktion nicht verfolgen, die nach den Lernpunkten fragt, steht nur
„Lernpunkte: N“ da. Grenzen: Funktionen, die eine Mod mit Ikarus/LeGo zur Laufzeit ersetzt, sieht der Trockenlauf
nicht; Unterricht, der nur Gold und keine Lernpunkte kostet, bekommt keine Vorschau.

Prüfung ohne Spiel: `tests/learnpreview` führt alle Funktionen einer `GOTHIC.DAT` bzw. `VELAYA.DAT` trocken aus
und listet die mit Lernpunktkosten (`cmake -S tests/learnpreview -B <dir>`).

## Ein Lichtkreis für Fackeln, Laternen und Lampen

Getragene und feste Fackeln, Laternen und Öllampen leuchten gleich stark und gleich weit (9 m bei `lampReach` 100,
der Regler „Reichweite der Lampen“ gilt damit auch für Fackeln). Kerzen und Lagerfeuer bleiben nach ihrer Größe.
Vom Nutzer im Spiel gesehen (28.12.): das Licht in dunklen Städten ist besser, die Radien waren vorher zu klein.

## Sichtbare Wahl im Gespräch

Nach jeder Wahl bleibt das Auswahlmenü kurz zu (0,3 s) und geht dann wieder auf. Ohne gesprochene Antwort, etwa beim
Stehlen oder Erzhacken über ein Gesprächsmenü, stünde sonst sofort dasselbe Menü da. Handel öffnet ohne Pause.
Nicht im Spiel geprüft.

## Rahmen hinter der Schlösserknack-Hilfe

Die Pfeilzeile der Hilfe (`[PATCHES] pickLockHelper`) liegt auf einem dunklen Kasten. Nicht im Spiel geprüft.

## Spinnweben leuchten nicht mehr in dunklen Höhlen

Durchscheinende Flächen bekamen das Licht von Himmel und Sonne auch unter Fels und leuchteten in schwarzen Höhlen.
Jetzt nimmt „Dunkle Höhlen“ ihnen dieses Licht, gemessen am Standort der Kamera. Grenze: Von der Höhle aus gesehen
werden auch solche Flächen am Ausgang dunkler. Nicht im Spiel geprüft.

## Konsole: ein Gespräch als geführt eintragen

`tell info <Name>` trägt ein Gespräch als vom Helden geführt ein, etwa ein nur in einem Kapitel angebotenes und
verpasstes: `tell info DIA_Vel_Wasili_165A` (Velaya, Münzsammler Wasili). Belohnungen und Tagebucheinträge des
Gesprächs gibt es dabei nicht. Konsole: im Spielmenü `marvin` tippen (oder Start mit `-devmode`), dann F2.
Nicht im Spiel geprüft.

## Weggeparkte Leute, Fackeln in Höhlen, Lagerfeuer mit Sitzendem 🤖

Am Totpunkt der Welt (`TOT`, dort warten oder verschwinden Figuren der Geschichte) trägt niemand eine Nachtfackel,
und niemand dort hält ein Feuer oder eine Lampe am Brennen. In Velaya liegt `TOT` hinter dem Fels der Höhle unter dem
Sonnenkreis.

Wer mehr als 8 m über oder unter einem Feuer steht und Fels dazwischen hat, zählt für dieses Feuer nicht. In Velaya
brannten die Höhlenfackeln dort wegen eines Ork-Spähers oben im Sonnenkreis.

Ein Lagerfeuer ohne Kessel und Spieß ruht am Tag (`campfiresRest`) nicht, solange jemand näher als 4 m daran sitzt
(Grimbalds Feuer in Velaya).
Nach dem Aufstehen brennt es noch eine Spielstunde weiter (vorher fiel es sofort in die Ruhe zurück, etwa wenn
Orks weggingen; vom Nutzer gemeldet). Nach dem Laden gilt das nur, wenn wieder jemand daran sitzt. **Nicht getestet.**

**Nicht getestet.**

## Speicherverbot der Mods (`saveLock`, an) 🤖

Die Skripte von Archolos sperren das Speichern in Szenen und in einzelnen Kämpfen (`ENABLESAVEGAME`). Solange die
Sperre gilt, verweigern Menü, Schnellspeichern und Autosave das Speichern, und eine Zeile im Spiel sagt das. Gesperrt
wird nur, wo der Mod es selbst verlangt; eine allgemeine Sperre in Kämpfen gibt es nicht. `[PATCHES] saveLock=0`
oder *Mod-Optionen → Spielhilfen und Inventar → Speichern* schaltet sie ab. Bei laufender Kamerafahrt wird unabhängig
davon nicht gespeichert. Noch nicht in einer gesperrten Szene im Spiel erprobt.

## Ansprechen, während jemand redet oder predigt (immer an) 🤖

Die Gesprächsskripte (`B_AssessTalk` in Gothic II und Velaya) leeren beim Ansprechen selbst die Befehlsschlange des
Angesprochenen. Der schon laufende Satz blieb aber stehen, und die Figur tat bis zu seinem Ende nichts, auch nicht das
Gespräch beginnen. Nimmt das Skript das Gespräch an, werden Satz, Ton und Untertitel jetzt abgebrochen. Lehnt es ab
(„Nicht jetzt“, oder die Figur hört gar nicht zu, wie der Irre in Velaya), bleibt alles wie bisher. Wer mit dem
Angesprochenen geplaudert hat, redet seinen eigenen Satz weiter.

**Nicht getestet**, nur gebaut.

## Rückwärtsgehen pariert (`backParry`, an) 🤖

Mit Ein- oder Zweihandwaffe werden Hiebe von vorn pariert, solange der Held zurückweicht, und nicht nur im kurzen
Fenster der Parade. Das gilt dadurch auch für die ganze Dauer einer getippten Parade. Wölfe und andere Gegner ohne
Waffe lassen sich wie bisher nicht parieren. *Mod-Optionen → Nahkampf*. **Nicht im Spiel getestet.**

## Schlossknacken: aktuelle Stelle

Die Hilfe (`pickLockHelper`) zeigt alle bekannten Drehungen; die in diesem Anlauf schon geschafften sind gelb, die offenen grau, in größerer Schrift mit Schatten (die
eckigen Klammern davor haben im Spiel nicht funktioniert, vom Nutzer gesehen). **Nicht im Spiel getestet.**

## Waffe und Zauber im Gespräch (`drawInTalk`, an) 🤖

*Mod-Optionen → Held und Leute → Leute* oder `[PATCHES] drawInTalk` (beide Starter). **Während geredet wird**, ziehen
und stecken die Waffentaste (zuletzt benutzte Waffe bzw. Zauber), 1 (Nahkampf), 2 (Fernkampf), 3 bis 0 (Zauber) und
belegte Schnellplätze mit Waffe oder Zauber; das Gespräch läuft weiter. Mit Umschalt tun die Zahlen dasselbe.
**Solange die Antworten zur Wahl stehen**, zieht keine dieser Tasten: Zahlen wählen nur die Antwort. Die Angriffstaste
schlägt, schießt und zaubert im Gespräch nicht. Ein Schnellplatz mit Trank oder Essen tut im Gespräch nichts. Gesperrt
ist das Ziehen auch, wenn der Held verwandelt ist, etwas benutzt (Bank, Kochstelle), in einem Skriptzustand steckt
oder in seiner Warteschlange mehr als Reden, Schauen und Drehen wartet. Nach dem Gespräch bleibt in der Hand, was
gezogen war. Gamepad: die Zieh-Tasten wirken im Gespräch noch nicht.

Skripte von Gothic 2 (kompilierte `GOTHIC.DAT` gelesen): Der Gesprächspartner in `ZS_Talk` hat keine Wahrnehmungen
und reagiert während des Gesprächs nicht; er steckt beim Gesprächsbeginn nur seine eigene Waffe weg. Danach, und bei
Umstehenden auch währenddessen, gilt `B_AssessDrawWeapon`: wen die Waffe stört, der fordert zum Wegstecken auf
(`ZS_ReactToWeapon`). Skripte von Mods wurden nicht geprüft.

**Nicht im Spiel getestet.** Nur gebaut und der Abgleich der beiden Starter geprüft.

## Hinlaufen statt „zu weit weg“ (`walkToUse`, aus) 🤖

*Mod-Optionen → Komfort → Hinlaufen* oder `[PATCHES] walkToUse=1` (beide Starter). Ist eine Truhe, ein Bett, ein
Amboss, ein Hebel, eine Tür, eine Leiter oder ein anderes benutzbares Ding im Fokus, aber weiter als 1,65 m weg, läuft
der Held hin und benutzt es dann einmal, statt „zu weit weg“ zu sagen. Ist er nah genug, setzt ihn das Spiel sonst
ruckartig an den Benutzungsplatz; bei mehr als 40 cm (oder mehr als 45° Drehung) geht er die letzten Schritte selbst
und dreht sich ein. Geht das nicht (blockiert, Stufe, im Wasser, Gegner greift an), wird er wie bisher hingesetzt.
Aufheben, Durchsuchen und Ansprechen versetzen den Helden nicht.

Schnellplündern (G) läuft ebenso zu einer Leiche oder offenen Truhe, die weiter als 3 m weg ist.

Der Held bewegt sich wie eben: Wer schleicht, schleicht den ganzen Weg, auch die letzten Schritte, und richtet sich
dafür nicht auf; wer geht, geht; wer rennt, rennt und geht nur die letzten Schritte. Beim Benutzen selbst gilt das
Verhalten des Spiels. Im flachen Wasser watet er; schwimmend oder tauchend läuft er nicht hin, dort gilt das Spiel wie
ohne den Schalter.

Der Weg ist gerade, sonst über das Wegenetz, und wird nur gegangen, wo die Probe der geraden Strecke besteht: keine
Lücke oder Stufe, kein Wasser über Kniehöhe, kein Schadensfeld (Feuer), keine Wand; Türen öffnet er nicht. Gibt es
keinen solchen Weg, kommt er nach 1,5 s nicht voran oder nach 15 s nicht an, gilt die übliche Meldung. Jede eigene
Bewegung, Sprung, Angriff, Waffe ziehen, ein Menü, ein Gespräch, Schaden oder ein angreifender Gegner brechen ab;
Umsehen mit der Maus nicht.

Nicht betroffen: Gegenstände, Leichen (normales Durchsuchen) und Gespräche, denn dort lehnt das Spiel nichts wegen der
Entfernung ab, sondern handelt aus der Fokusweite. Zauber auf Entfernung bleiben wie sie sind. Entfernungsprüfungen in
Skripten von Mods werden nicht erkannt.

**Nicht im Spiel getestet.** Nur gebaut und der Abgleich der beiden Starter geprüft.

## Tauschhandel wie in Gothic 1 (`barterTrade`, aus) 🤖

*Mod-Optionen → Komfort → Tauschhandel* oder `[PATCHES] barterTrade=1` (beide Starter). Statt sofort zu kaufen und zu
verkaufen, hat jede Seite unter ihrem Inventar ein Angebotsfeld. Links steht der Händler mit „Verlangt: Wert“, rechts
der Held mit „Angeboten: Wert“, dazwischen die Bilanz und die Schaltfläche zum Handeln. Gezählt werden die Preise des
Spiels: Ware des Helden zum Ankaufpreis (`TRADE_VALUE_MULTIPLIER`), Ware des Händlers zum vollen Wert, Geld zum
Nennwert.

| Was | Tastatur / Maus | Controller |
|---|---|---|
| eins ins Angebot oder zurück | Aktionstaste, Linksklick (gehalten: schneller) | Annehmen |
| zehn / hundert | Z / X | |
| ganzer Stapel | Sprungtaste, Umschalt+Klick | Stapel übertragen |
| Seite wechseln | links / rechts am Rand | linke / rechte Schulter |
| ins Angebot und zurück | unten aus der letzten Zeile / oben | genauso |
| handeln | Eingabe, Klick auf die Schaltfläche | X (Ablegen) |
| abbrechen | Esc, Inventartaste, Rechtsklick | Zurück |

- Getauscht wird nur, wenn das Angebot des Helden den Wert der verlangten Ware deckt. Fehlt etwas und hat der Held
  genug Geld, legt die erste Bestätigung den fehlenden Betrag dazu („Drauflegen“), die zweite handelt.
- Bietet der Held mehr, bleibt zuerst sein angebotenes Geld bei ihm, den Rest gibt der Händler als Wechselgeld. Wie
  bei jedem Verkauf im Spiel entsteht dieses Geld neu; die Börse des Händlers begrenzt es nicht. Das Geld, das der
  Held bezahlt, verschwindet wie bei jedem Kauf. Beides ändert die Händlerkasse (unten).
- Geld, das der Händler selbst bei sich hat, steht bei seinen Waren und kann mit verlangt werden.
- Das Angebot ist nur eine Ansicht: Bis zur Bestätigung verlässt nichts ein Inventar, Schließen verwirft es.
- Nicht anbietbar: Angelegtes und in der Hand Gehaltenes, Gegenstände mit `ITEM_MISSION` (strenger als der normale
  Handel dieser Engine) und was ein Mod beim Verkauf sperrt (`ITEM_IMPORTANT` in Chronicles of Myrtana, über
  denselben Haken wie beim Einzelverkauf).

Die Rechnung liegt in `common/game/barter.h`, geprüft von `tests/barter`. **Nicht im Spiel getestet.** Nur gebaut, die
Rechnung und der Abgleich der beiden Starter geprüft.

Töne: beim Verschieben ins Angebot das Klicken des Inventars, bei Münzen und beim Abschluss der Geldbeutel.
**Nicht gehört.**

### Händlerkasse (`traderPurse`, aus) 🤖

*Mod-Optionen → Komfort → Händlerkasse* (unter *Tauschhandel*) oder `[PATCHES] traderPurse=1` (beide Starter). Wirkt
nur zusammen mit `barterTrade`; der normale Kaufen-und-Verkaufen-Handel bleibt wie im Spiel.

- **Was der Händler hat:** die Münzen in seinem Inventar plus eine Kasse, die man nicht plündern kann. Die Anzeige
  „Seine Kasse“ nennt beides zusammen.
- **Füllung:** beim ersten Öffnen des Tauschbildschirms 25 % des Werts seiner Waren (ohne Münzen und Angelegtes),
  mindestens 200. Beginnt ein neues Kapitel (Skriptvariable `KAPITEL`), wird sie beim nächsten Öffnen auf den dann
  gültigen Betrag aufgefüllt, nie obendrauf gelegt. Ohne die Variable gibt es nur die erste Füllung. Münzen, die ihm
  die Skripte geben, zählen zusätzlich.
- **Zufluss:** was der Held bezahlt, kommt in die Kasse. **Abfluss:** Wechselgeld geht zuerst aus der Kasse, dann aus
  seinen Münzen. Münzen, die der Held als Ware verlangt, stehen nicht zugleich für Wechselgeld bereit.
- **Reicht es nicht:** die Bilanz zeigt das gekürzte Wechselgeld und „Er kann nicht zahlen“. Die erste Bestätigung
  meldet „Nochmal: er zahlt weniger.“, die zweite handelt; jede Änderung am Angebot setzt das zurück. Käme gar
  nichts zurück (kein Geld, keine Ware), wird nicht getauscht: „Er hat kein Geld mehr.“
- **Spielstände:** Die Kasse steht je Händler in einem eigenen Eintrag (`compat-trader-purse`). Alte Stände laden;
  die Kasse entsteht beim nächsten Öffnen. Ältere Programmstände überlesen den Eintrag und verlieren ihn beim
  Speichern. Bei abgeschaltetem Schalter bleibt die Kasse unverändert gespeichert.

**Nicht im Spiel getestet.** Nur gebaut, die Rechnung und der Abgleich der beiden Starter geprüft.

## Licht der Magier und Paladine (`mageLight`, an) 🤖

*Mod-Optionen → Licht, Feuer und Nacht → Fackeln bei Nacht* oder `[PATCHES] mageLight` (beide Starter). Gilt für die
Feuer-, Wasser- und dunklen Magier und in Gothic II für Paladine (nach der Gildennummer: G2 Paladin, Magier,
die „Suchenden“ als dunkle Magier, Wassermagier; G1 Feuer-, Wasser- und schwarze Magier). Nie für den Helden oder wen er
steuert, nie für Geister, Weggeparkte und Monster.

- **Statt der Fackel:** Wo sie nachts eine Fackel trügen (`npcTorches`), haben sie den gezogenen Lichtzauber in der
  Hand, mit dem Lichtschein von `spellGlow` (auch wenn dieser Schalter aus ist). Er geht unter denselben Bedingungen
  an und aus wie die Fackel, auch „höchstens ein Licht je Gruppe“ und „nicht am Licht“.
- **Vor einem Nahkampf im Dunkeln:** Wer im Angriff die Nahkampfwaffe ziehen oder die Fäuste heben will, wirkt erst
  den Lichtzauber wie der Held: Zauber ziehen (mit dem Schein in der Hand), Zaubergeste, Zauber wegstecken, dann erst
  die Waffe. In dieser Zeit (wenige Sekunden) wehrt er sich nicht und dreht sich nur zum Gegner. Das Licht (Paladine
  `PalLight`) erscheint am Ende der Geste über dem Kopf und bleibt bis 10 Sekunden nach dem Angriff.
  - Das gilt auch, wenn der Gegner schon in Reichweite ist: ein Treffer während des Zauberns bricht ihn ab, es gibt
    dann kein Licht und in diesem Kampf keinen zweiten Versuch; er zieht seine Waffe. Ebenso bei Kampfende oder nach
    8 Sekunden ohne Erfolg.
  - Wer die Waffe schon gezogen hat, wenn der Angriff beginnt, steckt sie nicht weg und bekommt kein Licht.
  - Kein Licht: bei Bogen, Armbrust und Zauber (ein brennendes geht dann sofort aus), beim Schleichen, am Tag, in
    Räumen des Levels und näher als „nicht am Licht“ an einem brennenden Licht.
- Nur Bild und Licht: kein Mana, kein Gegenstand, kein Zauber für Skripte, niemand reagiert wie auf einen gezogenen
  Zauber, nichts wird gespeichert. Beim Verstecken im Dunkeln (`darkSight`) gilt ein Träger als voll beleuchtet.
- Mods, die die Gildennummern anders belegen, können die falschen Leute treffen.

**Nicht im Spiel getestet.** Nur gebaut und der Abgleich der beiden Starter geprüft.

## Reichweite der Lichter neu geeicht (`lightReach`)

100 % sind jetzt das, was vorher 170 % waren: Fackeln, Laternen und Lampen leuchten etwa 15 m, Lagerfeuer üblicher
Größe etwa 19 m. Grundlage ist eine Schätzung (Fackel rund 100 cd, Lagerfeuer rund 500 cd, nicht an einer Quelle
geprüft) mit dem Abstandsgesetz; vom Nutzer so festgelegt. Der Schlüssel heißt neu `lightReach`, damit gespeicherte
alte Werte nicht obendrauf wirken. Kerzen reichen nur noch halb so weit (etwa 3 m statt 5,6 m) und sind bis dorthin
gleich hell; nach derselben Rechnung wären es 1,5 m, was die Räume sehr dunkel ließe. **Nicht im Spiel getestet.**
