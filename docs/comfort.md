# Komfortfunktionen und Mod-Optionen

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

Alle Schalter stehen unter *Einstellungen → Mod-Optionen* und in beiden Modstartern (`[PATCHES]` in `Gothic.ini`).

## Seiten im Menü

Die Übersicht zeigt zwei Spalten. Was nur mit einem anderen Schalter wirkt, steht eingerückt darunter und ist grau,
solange dieser aus ist.

| Spalte | Seite | Inhalt |
|---|---|---|
| Spielen | *Anzeige* | Oberflächengröße, Leisten, Werte, Kompass, Gegenstände finden, Questlog |
| Spielen | *Inventar und Beute* | Quickloot, Inventar, großes Bild |
| Spielen | *Komfort* | Autosave, Zeitraffer, Schlossknack-Hilfe |
| Spielen | *Bewegung* | Sprinten, Abrollen, Tauchen, Schwimmen, Animationen |
| Spielen | *Kampf und Zielen* | freies Zielen, Freunde schonen, Hiebweite, Rundumhiebe |
| Spielen | *Feuer* | echtes Feuer, Helligkeit der Flammen, Feuer nur bei Leuten, Hitzeflimmern |
| Bild und Welt | *Bild* | Sichtweite, Bloom, Tiefenschärfe, Nachschärfen |
| Bild und Welt | *Tage und Nächte* | Nacht, Mond, Fackeln bei Nacht, indirektes Licht, Tageslänge |
| Bild und Welt | *Fenster und Relief* | echte Fenster, Buntglas, Relief, Normalmaps |
| Bild und Welt | *Wasser* | Küstenwellen, Seegang, Schaum, Kräuselwellen |
| Bild und Welt | *Himmel* | Wolken (mit *Verdeckte Wolken sparen*), Dunst, Nebel, Sonnenstrahlen |
| Bild und Welt | *Wind und Nässe* | Wind, Bäume, Gras, nasses Land |
| Bild und Welt | *Wetterhäufigkeit* | Wettertempo, Zufallswetter und Anteile |
| Bild und Welt | *Wetter jetzt* | ein Wetter sofort starten (nur im Spielmenü) |

- Der Qt-Modstarter fasst dieselben Gruppen auf fünf Seiten zusammen, der Python-Starter auf je einen Reiter.
- 🤖 Bildschirmfotos aller Seiten in 3440x1440 und 1920x1080 von der KI geprüft. Von Menschen nicht geprüft.

## Qualitätsstufen

Über den Seiten steht *Qualität* mit *Niedrig*, *Mittel* und *Hoch*. Die Auswahl setzt die betroffenen Schalter einmal,
danach lässt sich jeder einzeln ändern. Passt der Stand zu keiner Stufe, steht dort *Eigene*.

| Schlüssel | Niedrig | Mittel | Hoch |
|---|---|---|---|
| `drawDistance` | 100 | 300 | 500 |
| `clouds3d` | 0 | 0 | 1 |
| `giMethod` | 0 | 0 | 4 |
| `zCloudShadowScale` (SSAO) | 0 | 1 | 1 |
| `bloom`, `sharpen`, `normalMaps`, `bumpMapping` | aus | an | an |
| `sunRays`, `lowClouds`, `groundFog`, `steam`, `heatHaze`, `stainedGlass` | aus | an | an |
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
- **Beute:** Quickloot auf `G` (Leiche, offene Truhe, lose Gegenstände in der Nähe; fremdes Eigentum bleibt liegen,
  abschaltbar), optional auch rechte Maustaste. Geleerte Leichen erscheinen nicht im Fokus.
- **Abrollen** (`smoothCollision`, aus): Der Held geht bis an ein Hindernis heran und gleitet mit dem Rest des Schritts
  daran entlang, statt sich wegzudrehen. Einzelheiten unten.
- **Sichtweite** (`drawDistance`, 300 %): Welt und Objekte werden weiter gezeichnet als im Spiel eingestellt. Nicht
  im Spiel geprüft, Bildrate nicht gemessen.
- **Finden:** `V` halten markiert lose Gegenstände, optional Truhen und Leichen mit Beute.
- **Oberflächengröße** (`interfaceSize`, 70 bis 250 %, Seite *Anzeige*): vergrößert Fenster und Text gemeinsam, also
  Menüs, Logbuch, Statusseite, Inventar, Dialoge, Briefe und Bücher, Kapitelbild, Meldungen und Anzeigen im Bild. Kein
  Fenster wächst über den Bildschirm hinaus; auf kleinen Bildschirmen endet das Wachstum daher früher.
- **Feinabstimmung:** Die Inventargröße und die drei Regler unter *Spiel* (Untertitel, Dialoge, Logbuch) wirken
  zusätzlich. Der Logbuch-Regler vergrößert jetzt auch das Fenster; vorher wuchs nur die Schrift und brach öfter um.
- **Nicht skaliert:** Ansichten, die Mods über Ikarus/LeGo selbst zeichnen. Sie richten sich nach dem Bildschirm.
- **Inventar:** Reiter, Suche, Größe und Spalten einstellbar, ausgewählter Gegenstand dreht sich groß im Vordergrund.
- **Fackeln bei Nacht** (`npcTorchRadius`, 40 m): Wer draußen und im Umkreis ist, die Hände frei hat und steht oder
  geht, trägt von Sonnenuntergang bis Sonnenaufgang eine Fackel. Sie ist nur zu sehen: Sie liegt in keinem Inventar,
  wird nicht fallen gelassen und nicht gespeichert.
  **Fackelschatten** (`npcTorchShadowRadius`, 15 m): So nahe Fackeln werfen Schatten, fernere bis 40 m leuchten nur und
  scheinen dabei durch Wände. **Nicht getestet.**
- **Feuer nur bei Leuten** (`fireRadius`, aus): Verlassene Feuer brennen nicht. Einzelheiten unten.
- **Weiteres:** Erfahrungsleiste, Werteanzeige, Kompass, Autosave, Rennen mit Begleitern, Zeitraffer, Schlossknack-Hilfe.
- **Konsole:** Tab ergänzt Befehle und listet mehrere Treffer.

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
Kampf und Zielen*, wirkt sofort. Mods mit eigenem GFA behalten dessen Einstellungen; für sie gilt dieser Schalter nicht.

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
- **Fertigkeit:** Sie streut den Pfeil nach der Formel und den Vorgaben von GFA, mit der Trefferchance des Talents als
  Genauigkeit. Bei 100 % weicht er höchstens 10 cm ab, bei wenig Fertigkeit 46 bis 75 cm.
- **Treffer und Schaden:** Was der Pfeil bis 45 m erreicht, trifft ohne zweiten Würfelwurf. Schaden wie sonst (Waffe und
  Geschick gegen Rüstung). Getroffen wird in derselben Fläche wie von allen Pfeilen.
- **Flug:** Anfangs ohne, danach mit wenig Schwerkraft.
- **Nicht enthalten:** Zauber, Anheben der Arme mit der Blickrichtung, Bewegen beim Zielen, Kopftreffer, Zugkraft und
  Rückstoß (nur mit GFA). Gothic 1 bleibt unverändert.
- **Herkunft:** Kamerawerte und Streuformel nach [Gothic Free Aim](https://github.com/szapp/GothicFreeAim),
  Copyright (c) 2016-2024 Sören Zapp, MIT-Lizenz.
- **Geprüft** (nur mit einem vorübergehenden Testtreiber, Gothic II, Gothic-1-Tasten, Bogen): Ziehen, Kamera, Drehen
  mit der Maus, Treffer am Ork in 8 m; Blickwinkel draußen und in drei Innenräumen; am Schaf in 80, 100, 150 und
  300 cm bei Fertigkeit 100 alle 16 Pfeile, bei denen das Fadenkreuz eine Figur meldete; Fadenkreuz im Bild.
- **Nicht geprüft:** Gothic-2-Tasten, Armbrust, Velaya, Mods mit GFA.
- **Offen:** Die Wirkung der Fertigkeit ist nicht belegt. Gegen den Ork in 8 m traf auch Fertigkeit 10 jedes Mal.
- **Bekannt:** Befreundete Figuren nehmen keinen Schaden und reagieren auf den Beschuss. Liegt eine Geländekante im Weg,
  kann der Pfeil hängenbleiben, obwohl die höhere Kamera darüber hinwegsieht (vermutet).

## Schläge merken (`attackBuffer`, an)
Status: 🤖 KI-geschrieben. Im Spiel nicht geprüft.

- **Vorher:** Ein Schlag (vorn, links, rechts), gedrückt während der Held taumelt (360 ms), pariert (600 ms) oder
  zurückweicht (560 ms), wurde verworfen.
- **Jetzt:** Der letzte solche Druck wird höchstens 700 ms gehalten und folgt, sobald der Held frei ist. Eine danach
  gedrückte Parade verwirft ihn. Kombofenster, Schaden und Dauer der Animationen bleiben gleich.
- **Annahme:** Ob das Original einen solchen Druck merkt, ist nicht belegt. Deshalb ein Schalter.
- **Gemessen** (Daten des Spiels, HUMANS, Velaya gleich): `T_STUMBLE` 9 Bilder bei 25 Bildern je Sekunde = 360 ms;
  Einhandschlag ohne Talent bis Treffer-Ende 840 ms.
- **Geprüft:** Übersetzung, Test `attack-buffer` für das Halten und Verfallen.
- **Offen:** Ob der Held im Original bei jedem Treffer taumelt. Hier bricht jeder Treffer den eigenen Schlag ab.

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
- Was als fremdes Eigentum gilt (Besitzvermerk oder Raum einer anderen Gilde), ist eine eigene Regel und muss nicht
  mit den Diebstahlregeln der Skripte übereinstimmen.
- Die Funktionen sind eigene Nachbauten, nicht die Union-Plugins.

## Streuung beim freien Zielen (`aimSpread`, 100 %)
Ohne die Mod Gothic Free Aim landet der Pfeil irgendwo im gezeichneten Kreis ums Fadenkreuz. Der halbe Öffnungswinkel
folgt dem Talent: 15° bei 10 %, 10° bei 30 %, 5° bei 60 %, 1,5° bei 100 %, dazwischen linear, höchstens 20°. Die
Werte stammen aus Conrads Erfahrung mit dem Bogen und aus dem Spiel (vorher zu leicht: 5° schon bei 30 %). Auch das
Spannen und Nachladen folgt dem Talent: 75 % des Animationstempos ohne Talent, 110 % bei 100 %. Ersetzt für diesen
Fall die Streuformel aus GFA.
Status: baut; **nicht getestet**.

## Feuer nur bei Leuten (`fireRadius`, aus)
Seite *Feuer*, 0 bis 100 m. Bei 0 brennen alle Feuer immer. Sonst brennt ein Feuer nur, solange jemand so nah ist.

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

## Echtes Feuer (`realFire`, aus) 🤖

Seite *Feuer* im Spielmenü, beide Modstarter; `[PATCHES] realFire` in `Gothic.ini`.

| Wert | Bild |
|---|---|
| 0 | wie im Original (Vorgabe): Flammen aus Partikelbildern, keine zusätzlichen Kosten |
| 1 | Flammen von Fackeln, Lagerfeuern und Kerzen als berechnetes Volumen |
| 2 | wie 1, dazu eine Strömungsrechnung für die Fackel des Helden und die zwei nächsten Lagerfeuer |

- **Volumen (1):** Je Flamme wird der Sehstrahl jedes Bildpunkts durch einen Quader geschritten. Die Form kommt aus
  Rauschen, das durch eine Flammenzunge aufsteigt, die Farbe aus der Temperatur. Draußen neigt sich die Flamme mit dem
  Wind, eine bewegte Fackel zieht sie hinter sich her. Wände, Figuren und Gegenstände verdecken sie.
- **Strömung (2):** ein Gitter von 40x56x40 Zellen je Flamme (Fackel 2,4 cm, Lagerfeuer 4,5 cm je Zelle): Transport
  nach Stam, „Stable Fluids“, SIGGRAPH 1999 (doi:10.1145/311535.311548), Auftrieb, Wirbelverstärkung nach Fedkiw, Stam
  und Jensen, „Visual Simulation of Smoke“, SIGGRAPH 2001 (doi:10.1145/383259.383260), 16 Jacobi-Schritte für den
  Druck. Das Gitter wandert mit seiner Flamme, das Gas bleibt zurück. Schnelle Bewegung zählt nur bis 1,2 m/s, sonst
  risse die Flamme ab.
- **Reichweite:** Fackeln bis 30 m, Lagerfeuer bis 45 m, Kerzen bis 8 m; im letzten Viertel wird auf die
  Original-Bilder überblendet. Höchstens 48 Volumen.
- **Welche Flammen:** die Effekte `TORCH`, `FIRE_MEDIUM`, `FIRE`, `FIRE_HOT` und die Kerzenflamme `FIRE_COMPLETE`.
  Zauber, brennende Figuren, Glut, grünes Feuer, Rauch und Funken bleiben, wie sie sind.
- **Unverändert:** das Licht der Flammen, „Feuer nur bei Leuten“, Hitzeflimmern, Spielstände. Unter Wasser und im
  Pathtracer gibt es die Original-Bilder.
- Code: `common/graphics/realfire.*`, `shader/fire/`.

**Geprüft** (🤖, Skriptläufe im Testfenster, Velaya nachts, 3440x1384, RTX 5070 Ti; nicht von einem Menschen gespielt):

- Bildvergleiche Original, Volumen, Strömung: Fackel stehend und verschoben, ein Lagerfeuer, Kerzen in einer Taverne.
  Umschalten zwischen den Stufen im laufenden Spiel.
- Kosten in dieser Ansicht (eine Fackel, ein Lagerfeuer), geschätzt durch 30- und 60-fach wiederholtes Zeichnen:
  Stufe 1 etwa 0,1 bis 0,25 ms je Bild, Stufe 2 etwa 0,3 bis 0,8 ms.

**Nicht geprüft:** im Spiel mit Laufen und Rennen (der Test verschiebt den Helden ohne Laufanimation), Bewegtbild über
längere Zeit, Ausgehen der Feuer bei `fireRadius`, Speichern und Laden mit eingeschalteter Option, Regen und Sturm,
Wasser, DLSS/FSR, GTX 1660, Gothic 1, Android, andere Mods. Vulkan-Validierung stand nicht zur Verfügung.

