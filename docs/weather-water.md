# Wetter und Wasser

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

## Was es gibt
- **Tageswetter** (`weather=1`): aus der Tagesnummer gezogen (klar, bedeckt, Regen, Gewitter, Sturm, Nebel, Aprilwetter), Anteile
  einstellbar. Je Tag ein Zeitfenster von 2 bis 7 Spielstunden (Gewitter: 45 bis 75 Minuten); außerhalb davon
  und an klaren Tagen ziehen lockere Wolken, ganz wolkenlos ist nur etwa jeder zehnte Tag. Spielstände brauchen dafür nichts.
- **Jetzt starten:** je Wetterart unter *Mod-Optionen → Himmel und Wetter → Wetter jetzt*, Nebel zusätzlich zu jeder anderen. Konsole: `zstartrain` (nur Regen).
- **Wolken:** flache, ziehende Decke (`shader/sky/cloud_deck.glsl`) mit Wolkenschatten. Mit `cloudsFromSky=1`
  (Standard) geben Himmelsbilder des Spiels der Decke Ränder und Struktur (`SKYRAINCLOUDS`, sonst die Tageswolken;
  zur Laufzeit aus den Spieldaten, nichts wird mitgeliefert), mit `0` sind es die berechneten Wolken.
- **Gewitterwolke:** meist eine, selten zwei oder drei. Sie wächst über gut eine Minute von der Haufenwolke über den
  Wolkenturm (Cumulus congestus) zum Cumulonimbus, dessen Amboss sich über den Himmel schiebt; dann schließt die Decke.
  An einem von drei klaren Tagen ziehen mittags Haufenwolken auf, eine davon türmt sich auf, ohne Gewitter.
- **Sturm:** starker, böiger Wind ohne Blitz (`windStrength`); Bäume, Regen, Wolken und Meer folgen ihm.
- **Alle Bäume im Sturm** (`windAllTrees`, aus): auch die in der Welt unbewegten Bäume und Büsche, nach Meshnamen
  ausgewählt. Nicht im Spiel geprüft.
- **3D-Wolken** (`clouds3d`): flache, breite Haufenwolken, Decke, Gewitterturm und Amboss als Volumen, aus
  3D-Rauschen geschnitten (`shader/sky/clouds_march.frag`). Hoch aufgetürmt sind nur der Wolkenturm und die
  Gewitterwolke. **Verzweigte Blitze** mit Donnerverzögerung nach Entfernung.
- **Wolken grob berechnen** (`cloudsCoarse`, aus): lange Schritte durch leere Luft, dünne Schleier werden schwächer. 🤖
  Zahlen in [performance.md](performance.md#zweite-runde-zweig-kernels2-).
- **Schäfchenwolken** (Altocumulus): an zwei von fünf Tagen ziehen bei heiterem Wetter für einige Stunden Felder kleiner
  Wolkenballen in 4200 m Höhe durch, mal wenige, mal ein Himmel voll. Ob und wann, steht im Tageswetter
  (`Weather::fleece`). Gezeichnet als dünne Schicht in voller Auflösung (`cloudFleece` in
  `shader/sky/cloud_deck.glsl`), nicht als Volumen, und unabhängig von `clouds3d`. Sie werfen keinen Schatten und
  erscheinen nicht in Spiegelungen.
- **Mondphasen und Mondbahn** (`moonPhases`, an): Monat von 29,5 Tagen; der Mond geht wie die Sonne auf und unter,
  um seine Phase später (Vollmond bei Sonnenuntergang), und steht im Monatslauf höher und tiefer. Das Nachtlicht folgt
  Phase und Höhe. Nicht im
  Spiel geprüft.
- **Nebel:** Schwaden wechselnder Dichte (`fogStrength`), örtliche Nebelzonen der Welten, Regler für den blauen Dunst
  (`hazeStrength`).
- **Nasses Land** (`wetness=1`, Stärke `wetnessStrength`): Regen macht alles unter freiem Himmel dunkler und
  glänzend, binnen etwa 40 Sekunden. Nach dem Regen trocknet es in rund 10 Minuten, bei Sonne und Wind in einem
  Drittel der Zeit, fleckig statt gleichmäßig.
- **Pfützen** erscheinen erst nach etwa drei Minuten starken Regens, füllen sich dann über vier weitere und halten
  rund eine halbe Stunde. Sie liegen auf flachem
  Boden, wo ein an die Welt gebundenes Rauschen und, soweit bekannt, die Mulden des Geländes sie hinlegen, und stehen
  zuerst in den dunklen Fugen der Textur. Sie spiegeln Himmel und Sonne, mit eingeschalteter Bildschirmspiegelung
  (Wasserspiegelung des Spiels) auch die Umgebung. Tropfenringe im Regen, auch auf Seen und Meer.
- **Trocken unter Dächern und in Höhlen:** eine Karte der höchsten Fläche der Welt über jedem Ort (1 m je Zelle, beim
  Laden aus dem Weltmesh gebaut, `common/graphics/roofmap.h`). Was deutlich darunter liegt, bleibt trocken.
- **Nässe ohne Spielstand:** beim Laden und nach dem Schlafen wird sie aus dem Tageswetter der letzten 24 Stunden
  nachgerechnet. Von Hand gestartetes Wetter geht dabei nicht ein.
- Zwei Vollbilddurchläufe (`shader/lighting/wet_surface.frag`, `wet_reflection.frag`); bei trockenem Land läuft
  keiner.
- **Meer** (`waterCoast=1`): Dünung läuft vom offenen Meer zum Festland und bricht an der Küste, Schaumkronen bei
  Wind (Abschnitt „Dünung vom offenen Meer“), Schaum mit Löchern, Höhe nach Wetter
  (`seaStrength`). Schwimmende werden auf Wellenhöhe gezeichnet, optional schneller mit den Wellen (`waveSwim`).
Below 100 % the setting works with its cube (50 % is an eighth of the full haze), above it linearly; not tested.

## Kein Wasser in Schiffen 🤖

Die Wellen heben das Wasser über die flache Fläche des Originals. Dadurch lief die See sichtbar durch Schiffe, die vor
Anker liegen, und durch Boote. Seit dem Zweig `hullwater` gilt:

- **Rümpfe** werden beim Laden gesucht (`common/graphics/hullmap.cpp`): jedes Objekt überwiegend aus Holz, das die
  Meereshöhe kreuzt, und das Holz der Levelgeometrie (das Hafenschiff von Khorinis gehört zu ihr). Was die
  Querschnitte knapp unter, auf und über der Wasserlinie umschließen, von oben gesehen, ist ein Rumpf. Pfosten,
  einzelne Planken und gestrandete, aufgebrochene Wracks umschließen nichts. In der Levelgeometrie zählt nichts über
  1500 m².
- **Darin** wird kein Meerwasser gezeichnet (`shader/water/hull.glsl`), auch nicht das, das im Original flach in
  offenen Booten steht.
- **Daneben** sind die Wellen ruhiger: am Rumpf 35 %, ab 7 m volle Höhe. Mitschwimmen und Unterwasserbild folgen dem.
- Ein Schalter fehlt; die Maske gilt auch bei abgeschalteten Wellen.
- **Was sich bewegt** (`common/world/hulltracker.cpp`): Die Maske der Levelgeometrie bleibt, jedes Objekt ist ein
  eigener Körper. Mover (auch das Totenschiff von Velaya, das die Leveldatei hoch über dem Land parkt), Schiffe der
  Mods (`OG_Ship...`, alle Teile zusammen), von Skripten gesetzte feste Objekte und ausgeblendete oder umgestürzte
  Objekte werden fünfmal je Sekunde angesehen. Hat sich einer am Wasser um mehr als 25 cm oder knapp 3 Grad bewegt,
  oder ist er zur Ruhe gekommen, wird die Maske in einem eigenen Thread neu zusammengesetzt. Ein fahrendes Schiff kann
  die Maske deshalb kurz hinter sich herziehen (ein Fünftel Sekunde plus Rechenzeit).
- **Grenzen:** nur das Meer (Höhe der Küstenkarte), nur Objekte mit Kollision. Was aus Holz sonst einen Raum im
  Wasser umschließt (ein Holzhaus, dessen Wände ins Meer reichen), bleibt innen ebenfalls trocken.

Geprüft von der KI im Spielfenster (RTX 5070 Ti, 3440x1384, Standbilder, Sturm): Ahssûn, die Schiffe vor Anker und
ein Boot am Steg, gegen den Stand davor (Wasser auf dem Mitteldeck und im Boot, danach trocken; ohne Wellen sind beide
auch im alten Stand trocken); Velaya, Hafen von Khorinis (keine Auffälligkeit). Nicht geprüft: von Menschen, das
Schwimmen neben Rümpfen, andere Mods.

Zu dem, was sich bewegt, von der KI geprüft: Velaya, Spielstand im Totenschiff (Standbilder: Laderäume und Decks trocken,
Boote im Hafen ebenso; ein gültiges Vergleichsbild ohne die Änderung fehlt) und eine Rechnung außerhalb des Spiels
(ohne Totenschiff und mit Movern an ihrem Platz in der Leveldatei ist die Maske Punkt für Punkt die alte; das abgesenkte
Schiff ist neu darin). Nicht geprüft: von Menschen, die Fahrt des Totenschiffs selbst, Schiffe der Mods (`OG_Ship`).

## Boote schaukeln 🤖

`[PATCHES] boatRocking` (an; *Mod-Optionen → Wasser*, Starter): Kleine Boote bis 18 m Länge, die im Meer liegen, heben,
rollen und stampfen ein wenig mit dem Seegang, im Sturm mehr (Rollen höchstens etwa 1,6 Grad, Hub 4 cm).

- **Nur das Bild** bewegt sich; die Kollision bleibt stehen. Die Ausschläge sind so klein, dass wer im Boot steht,
  um wenige Zentimeter daneben liegt. Dinge, die getrennt im Boot liegen, bewegen sich nicht mit.
- **Bewegt werden können** nur Boote, die eigene Objekte der Leveldatei sind (auch Mover), bis 100 m um die Kamera.
- **Still bleiben:** große Schiffe (Figuren, Ladung, Leitern und Laufplanken darauf müssten mitbewegt werden, mit
  ihrer Kollision) und Schiffe, die Teil der Levelgeometrie sind, wie das Hafenschiff von Khorinis (gar nicht
  beweglich).
- Von der KI nur an Standbildern geprüft (die Boote stehen leicht anders); die Bewegung selbst hat niemand gesehen.
- Für große Schiffe als Objekte (z. B. die vier vor Anker in Ahssûn) bräuchte es das Mitbewegen von Kollision, Deck
  und allem darauf, wie bei `OG_Ship` ([mod-api.md](mod-api.md)).

## Geprüft
- Von Conrad im Spiel bestätigt (23.12.2026): Gewitter sieht gut und richtig dunkel aus; Mitschwimmen auf den
  Wellen funktioniert; der Sturm ist gut, die
  Baumbewegung mit Biegen vom Fuß aus ist besser als das frühere Kippen.
- Nasses Land, von der KI im Spielfenster geprüft (Hauptspiel, Khorinis, 3440x1384, RTX 5070 Ti, Mesh-Shader,
  bindless, Software-Strahlenschatten): Stadt und Wiese nass gegen trocken; Pfützen mit Spiegelbild; Tropfenringe auf
  Pfützen. Mit eingefärbter Nässe: nichts nass in Rathaus, Hafenkneipe, Taverne, Xardas' Turm und fünf Höhlen; durch
  Tür und Höhleneingang ist das nasse Land draußen zu sehen. Gemessen: 0,5 bis 0,6 ms je Bild im Regen, 0 trocken.
  Mit von Hand gestartetem Regen mitgeschrieben: nass nach unter einer Minute, Pfützen halb voll nach gut zwei (vor der
  Verzögerung um drei Minuten, diese ist nicht im Spiel geprüft).
- Automatisch: nur die Mischung der Nebelzonen (`tests/zonefog`). Alles andere: baut, teils Vorschaubilder außerhalb
  des Spiels, teils Rückmeldungen beim Spielen.

## Nicht geprüft oder offen
- Schatten unter der Wolkendecke, Regengeräusch: nicht im Spiel bestätigt. Bildrate mit Wetter nicht gemessen.
- Ohne Schalter flache Wolken. 3D-Wolken (Schalter, Standard aus): von der KI im Spielfenster geprüft (Velaya und
  Hauptspiel), von Menschen noch nicht. Geprüft an Standbildern: Bedeckung 30 bis 100 %, Mittag, tiefe Sonne,
  Nacht, Regen, Blitz, Gewitterturm in allen Stufen, mit `cloudsFromSky=1`. Geprüft an Bildfolgen: ziehende Wolken
  bei stehender Kamera, langsamer und schneller Schwenk.
- 3D-Wolken werden über die Bilder hinweg gesammelt (`shader/sky/clouds_resolve.frag`). Nach einem schnellen
  Schwenk ist neu ins Bild gekommener Himmel etwa eine Sekunde lang weicher. Nachts sind die Wolken schwarz.
- Gemessen bei 3440x1384 auf einer RTX 5070 Ti: 1,1 ms je Bild für die Wolken, 1,6 ms mit Gewitterwolke.
- Blitze: nicht im Spiel geprüft.
- Nasses Land, nicht geprüft: Tropfenringe auf Seen und Meer aus der Nähe; das Trocknen über die Zeit im Spiel;
  das Nachrechnen nach Laden und Schlafen; andere Schattenverfahren als die Software-Strahlenschatten; Mods.
- Nasses Land, Grenzen: Das Bild kennt kein Material, also dunkelt fast alles gleich (Stein wie Haut und Metall).
  Gebäude, die Objekte statt Teil des Weltmeshs sind (Zelte, manche Hütten in Mods), gelten nicht als Dach. Bäume
  halten keinen Regen ab. Unter einem Schrägdach kann ein Balken dicht unter der Dachhaut als nass gelten (in einem
  von vier geprüften Häusern ein Streifen, 0,4 % des Bildes). Pfützen spiegeln nicht, was außerhalb des Bildes liegt.
- Wellen ändern nur die Darstellung, nicht die Kollision. Seen und Teiche haben keine
  Küstenwellen.

## Aprilwetter 🤖

`[PATCHES] weatherApril` (Anteil der Tage in Prozent, Standard 10) unter *Mod-Optionen → Himmel und Wetter → Wetterhäufigkeit*, sofort starten
unter *Wetter jetzt* (`weatherNowApril`).

- **Ablauf:** lockere Haufenwolken mit wanderndem Schatten, dazu etwa alle vier Minuten Spielzeit eine dunkle
  Schauerwolke. Sie bildet sich weit im Luv, zieht mit dem Wind heran und löst sich im Lee auf; eine von fünf zieht
  seitlich vorbei. Am Ort regnet es etwa zwei Minuten, die letzten davon nach Abzug der Wolke.
- Von Hand gestartet, steht die erste Wolke nach 70 Sekunden über dem Spieler, Regen ab etwa 35 Sekunden.
- Unter der Wolke wird es dunkel (Wolkenschatten und Umgebungslicht), davor kommt eine Bö. Aus manchen Schauern
  fällt in der Mitte Graupel (fallende Körner, die liegen bleiben, siehe unten; kein eigenes Geräusch). Kein Blitz.
- Ein Tag mit Aprilwetter beginnt zwischen 5 und 18 Uhr und dauert 8 bis 13 Spielstunden.
- **Regenschaft:** Die Schauer ist von außen als grauer Schleier unter ihrer Wolke zu sehen.
- **Regenbogen** (`shader/sky/rain.frag`): um den Gegenpunkt der Sonne, Hauptbogen 40,7 bis 42,3 Grad (rot außen),
  Nebenbogen 50,6 bis 52,9 Grad (Farben umgekehrt, 30 % der Stärke), dazwischen Alexanders dunkles Band; die ganze
  Fläche innerhalb des Hauptbogens ist aufgehellt. Winkel
  nach [Wikipedia, Rainbow](https://en.wikipedia.org/wiki/Rainbow). Nur bei Sonne über dem Horizont, nicht nachts,
  nur wo Tropfen in der Luft sind (Regen am Ort oder Regenschaft) und die Sonne sie erreicht. Unter geschlossener
  Decke also keiner; bei gewöhnlichem Regen erscheint er, wenn die Sonne durchkommt. Helligkeit nach Augenmaß. Die
  Tropfenoptik (Überzählige Bögen, Abhängigkeit von der Tropfengröße) ist nicht nachgebildet.

Geprüft, von der KI im Spielfenster (Hauptspiel, Spielstand bei Khorinis, 3440x1384, RTX 5070 Ti, Standbilder,
von Hand gestartet, mit angehobener Testkamera):

- ein Schauer von trocken über Regen und Sonne mit Regen bis wieder trocken, mit 3D-Wolken und mit flacher Decke;
- Regenbogen mit Haupt- und Nebenbogen bei Sonne gegenüber dem Schauer, keiner nachts und keiner unter
  geschlossener Regendecke;
- gewöhnlicher Regen, abgeschaltet: der Bogen steht danach in dem Himmel, der sich öffnet, sobald Sonne auf die
  Tropfen fällt (in der Ferne fällt der Regen dafür rund zweieinhalb Minuten weiter, nur für den Bogen);
- Kosten: der Regendurchlauf 0,46 ms je Bild im Aprilschauer, 0,39 ms bei gewöhnlichem Regen (beides mit Bogen),
  rund 0,16 ms, wenn nur ein ferner Schauer und sein Bogen zu zeichnen sind, 0 ohne Regen. 3D-Wolken wie bei
  anderem Wetter (Marsch und Sammeln zusammen 1,9 ms im April, 2,1 ms bei Regen). Gesamtzeiten je Bild schwankten
  durch andere Programme auf der Grafikkarte und sind nicht angegeben.

Nicht geprüft: von Menschen; flüssige Bewegung beim Laufen und Schwenken (nur Standbilder); der Ablauf eines
Aprilwetter-Tages aus der Tagesziehung samt Nässe nach Laden und Schlafen; Ton; Velaya und andere Mods; Wüstenwelten;
Pfadtracing-Modus.

## Liegender Graupel 🤖

`[PATCHES] hailLayer` (an; Menü *Mod-Optionen → Wasser und Wind → Wind und Nässe*, Starter). Graupel aus einem
Aprilschauer bleibt als dünne weiße Schicht liegen.

- **Wo:** auf allem unter freiem Himmel, das nach oben zeigt: Boden, Dächer, Stände, Pflanzen. Zuerst fleckig, dicker
  in Mulden und hinter dem, was gegen den Wind steht; auch geschlossen scheint der Untergrund noch durch.
- **Wo nicht:** unter Dächern, in Häusern und Höhlen, auf und unter offenem Wasser (auch auf Seerosenblättern und bis
  40 cm über dem Wasserspiegel nur teilweise oder gar nicht), auf Figuren, in Wüstenwelten. Dafür merkt sich die
  Dachkarte je Ort jetzt auch die Höhe des Wassers (zweiter Kanal, `common/graphics/roofmap.cpp`).
- **Ablauf:** bei kräftigem Graupel in etwa 45 Sekunden geschlossen. Danach schmilzt er: unter grauem Himmel in bis zu
  fünf Minuten, in der Sonne in etwa zwei, mit Regen schneller. Was schmilzt, macht den Boden nass und füllt Pfützen;
  solange etwas liegt, trocknet nichts. Ohne Spielstand, wie die Nässe: nach Laden und Schlafen nachgerechnet.
- **Bild:** die Farben im G-Buffer werden zu Weiß gezogen (`shader/lighting/hail_surface.frag`, Muster in
  `hail.glsl`), Sonne, Schatten und Lampen wirken also von selbst. Das Muster liegt fest in der Welt. In der Sonne
  glitzern einzelne Körner (`wet_reflection.frag`).
- **Kosten** (RTX 5070 Ti, 3440x1384, Zeiten des Programms je Durchlauf): die beiden Nässe-Durchläufe samt Graupel
  zusammen rund 0,47 ms je Bild bei voller Decke, gegenüber rund 0,3 ms im Regen davor. Ohne Nässe und Graupel läuft
  keiner.
- **Geprüft von der KI im Spielfenster** (Hauptspiel, Khorinis, Mesh-Shader, bindless, Software-Strahlenschatten,
  Standbilder, Aprilwetter von Hand): trocken, fleckig, geschlossen, beim Schmelzen; Platz mit Dächern und Ständen,
  Seerosenteich mit Schilf; in der Hafentaverne nichts.
- **Nicht geprüft:** von Menschen; das Glitzern (in keinem Bild schien die Sonne nah auf Körner); Schwimmen oder
  Flimmern in Bewegung (nur Standbilder); TAA/FSR; Höhlen; Nachrechnen nach Laden und Schlafen; Schalter aus (nur als
  Zeitmessung); Wüstenwelten; Velaya und andere Mods; ältere Grafikkarten; Android; Pfadtracing (dort keine Schicht).
- **Grenzen:** Die Schicht hat keine Höhe (Trittspuren siehe *Spuren im Graupel*). Gegenstände, die Figuren tragen, können weiß werden.
  Was Objekt statt Weltmesh ist (Zelte), gilt nicht als Dach. Sie schmilzt überall gleich schnell, auch im Schatten.

## Nasse Pflanzen 🤖

- Ausgeschnittene Flächen, die stehen oder schräg liegen (Gras, Schilf, Blätter, Wasserpflanzen), galten dem
  Nässe-Durchlauf als Hauswand und blieben unten trocken: Im Bildvergleich im Regen am Teich waren die Halme mit und
  ohne Nässe gleich. Jetzt werden sie ganz nass, etwas stärker dunkel, mit wenigen Tropfen und schwachem Glanz. Die
  Wirkung ist zurückhaltend (im geprüften Bild rund 5 bis 10 % dunkler).
- Dazu markiert der G-Buffer ausgeschnittene Flächen und bewegte Körper im niedrigsten Bit der Normale.
- Das Wasser selbst ist unverändert.
- **Nicht geprüft:** von Menschen; die Tropfen und der Glanz in der Sonne; Bäume aus der Nähe; Mods.

## Gras weicht aus 🤖

`[PATCHES] grassBend` (an; Menü *Mod-Optionen → Landschaft → Wiesen und Pflanzen*, Starter): Gras, Farne, kleine Pflanzen und Büsche biegen sich vor dem
Helden und vor bis zu elf nahen Figuren zur Seite, und hinter Gehenden schwingen sie zurück.

- Seit der Wiesen-Arbeit ist der Umkreis kleiner: 55 cm statt 120 cm, die Spitze gibt höchstens 45 cm statt 95 cm nach.
- Welche Pflanzen nachgeben, entscheidet der Meshname (`GRASS`, `BUSH`, `FARN`, `PLANT`, `WEED`, `REED` u. a.) und eine
  Höhe bis 4,5 m. Bäume, Steine, Wurzeln, Stümpfe und hängende Pflanzen bleiben unbewegt.
- Die Weizenfelder im Hauptspiel geben nicht nach: Sie gehören nach bisherigem Stand zum Weltmesh, nicht zu Objekten.
  Die Ursache ist vermutet, nicht geprüft.
- Vorbild ist die Funktion des D3D11-Renderers für Gothic; von dessen Code wurde nichts übernommen.
- Geprüft von der KI im Spielfenster (Hauptspiel, Wiese bei Khorinis): Bilder mit und ohne Wirkung im selben
  Spieltakt, Biegen folgt dem gehenden Helden und klingt hinter ihm ab. Velaya: nur die Meshnamen.
- Kosten: auf einer RTX 5070 Ti bei 3440x1384 nicht messbar (unter 0,01 ms je Bild).
- **Nicht geprüft:** von Menschen; bewegte Bildfolgen mit TAA/FSR; Strahlenschatten-Verfahren außer den
  Software-Strahlenschatten; andere Mods.

## Tiefe Wolken und Bodennebel 🤖

`[PATCHES] lowClouds` und `groundFog` (Prozent, 0 bis 200, Standard 100, 0 aus; Menü *Mod-Optionen → Himmel und Wetter → Wolken* und *Dunst und Sonne*, Starter). Beides
hängt nicht am Schalter für das Zufallswetter.

- **Bodennebel** liegt flach über dem Land und dicker in weiten Senken, auch über dem Wasser. Er kommt morgens (um den
  Sonnenaufgang, nicht an jedem Tag gleich), nach Regen (mit der Nässe) und bei Nebelwetter; mittags an trockenen Tagen
  keiner.
- **Tiefe Wolken** sind Bänke aus Rauschen, 25 bis 105 m über der weiträumigen Höhe des Geländes. Sie ziehen mit dem
  Wind über Täler und sammeln sich zum Horizont hin. Wie viele, hängt von Tag und Wetter ab.
- Keine in Wüstenwelten, unter Wasser, in Räumen und tief unter der Oberfläche (Höhlen).
- Die Höhen kommen aus dem Weltmesh (samt Wasser), beim Laden grob gerastert (`RoofMap::level`). Gebäude und Felsen,
  die Objekte sind, zählen nicht.
- Ein Vollbilddurchlauf in halber Auflösung (`shader/sky/low_fog.frag`), danach nach Tiefe hochgerechnet.
- **Grenzen:** Durchsichtige Flächen und Partikel werden nach der Tiefe dahinter benebelt, wie beim Dunst: Eine Flamme
  vor fernem Hintergrund bekommt etwas zu viel Nebel. Keine Schatten, keine Spiegelung im Wasser, kein Licht von Fackeln.
  Nicht im Pathtracing-Modus.
- Vorbild ist der D3D11-Renderer für Gothic; von dessen Code wurde nichts übernommen.

## Dampfendes Land 🤖

`[PATCHES] steam` (Prozent, 0 bis 200, Standard 100, 0 aus; Menü *Mod-Optionen → Wasser und Wind → Wind und Nässe*, Starter). Nasses Land
dampft in warmer Sonne: dünne Schwaden steigen ein bis zwei Meter von Boden, Pfützen und Dächern auf und treiben mit
dem Wind.

- **Wann:** nur mit Nässe, Pfützen oder schmelzendem Graupel, ohne Regen und ohne Nebel. Von 12 bis 18 Uhr, am
  stärksten etwa 13 bis 15 Uhr (um 12 erst ein Viertel). Je kürzer der Tag (`dayLength`), desto weniger; bei 9 Stunden
  und weniger gar nicht, ab 14 voll.
- **Sonne:** keiner unter geschlossener Wolkendecke (ab drei Vierteln Bedeckung). Unter einzelnen Wolken dampft es nur
  dort, wo die Sonne hinkommt (dieselbe Rechnung wie die Wolkenschatten), und nicht im Schatten von Häusern, Mauern und
  Hügeln des Weltmeshs (vier Stichproben zur Sonne hin in der Dachkarte).
- **Wo:** ein Platz je 1,4 m eines festen Rasters, bis 55 m um die Kamera. Ob dort Wasser steht, sagt dieselbe Rechnung
  wie bei der sichtbaren Nässe (`wetness.glsl`), also schrumpfen die dampfenden Flecken mit dem Trocknen. Höhe aus der
  Dachkarte: nichts unter Dächern und in Höhlen, nichts auf Wasserflächen, nichts in Wüstenwelten.
- **Trocknen:** solange es dampft, trocknet das Land bis zu 35 % schneller (mit `steam=0` nicht).
- **Dunkler Untergrund:** seit dem Hinweis des Nutzers dampft es nur über dunklen Flächen (Farbe des Bildpunkts am
  Boden), und die Schwaden sind gut halb so dicht wie zuvor. **Nicht getestet.**
- **Technik:** weiche, zum Betrachter gedrehte Flächen (`shader/sky/steam.vert`, `steam.frag`), kein Volumen.
- **Grenzen:** Dächer und Zelte, die Objekte statt Weltmesh sind, gelten nicht (wie beim nassen Land): Darunter kann es
  dampfen. Bäume und Objekte werfen für den Dampf keinen Schatten. Keine Spiegelung im Wasser. Nicht im
  Pathtracing-Modus.
- **Geprüft** von der KI in gesteuerten Läufen (25.12.2026, RTX 5070 Ti, Fenster 3440x1384, Velaya und Hauptspiel):
  nach Regen um 14:00 Schwaden über Wiese, Weg und Dächern, von Bild zu Bild steigend und treibend; keine um 20:00 und
  unter bedecktem Himmel. Trocknen: um 14:00 Nässe 0,72 mit Dampf gegen 0,79 mit `steam=0`. Kosten des Durchlaufs
  0,10 bis 0,14 ms je Bild (ohne VSync), 0 ohne Dampf. Bilder: `~/Games/opengothic/april-shots/steam/`.
- **Nicht geprüft:** von Menschen; das Bild in echter Bewegung (nur Einzelbilder mit festem Zeitschritt); Pfützen (in
  den Läufen hatten sich noch keine gebildet); schmelzender Graupel; Höhlen und Innenräume; Aprilwetter mit
  Wolkenschatten; andere Tageslängen; Wüstenwelt; Android.
- **Aufgefallen:** an der Hafenstelle von Khorinis (`NW_CITY_HABOUR_05`) dampft nichts, die Stärke ist dort 0.
  Vermutlich steht die Kamera in einem als Raum benannten Bereich, wo auch Regen und Bodennebel aussetzen.

## Horizont und Dämmerung 🤖

- **Unter dem Horizont** setzen sich Himmel und Wolken fort wie knapp darüber (`cloudEyeView`). Die flache Spielwelt
  endet, oft unter Augenhöhe; vorher lag dort zwischen Land und Wolken der Boden des Himmelsmodells. Die 3D-Wolken
  werden 30 km weit verfolgt, darunter (etwa 3 Grad über dem Horizont) gehen sie in ein gleichmäßiges Band über.
- **Himmel bei tiefer Sonne** (`duskShade`): zur Sonne hin heller und am Horizont rötlich, gegenüber dunkler und
  kühl, tief unten der Erdschatten. Der Dunst folgt. Tagsüber unverändert. Die Faktoren sind nach Augenmaß gesetzt.
- **Wolken bei tiefer Sonne** (`cloudAtDusk`): gegen den hellen Horizont dunkel mit rötlichen dünnen Rändern, auf der
  dunklen Seite heller als der Himmel und von unten angestrahlt. Sie sehen die Sonne etwas länger als der Boden
  (rund eine halbe Spielstunde nach Sonnenuntergang), danach stumpf blaugrau, nachts halb durchsichtig. Farbige Ränder sind begrenzt.
- Geprüft von der KI im Spielfenster (Hauptspiel, 3D-Wolken an, Standbilder von 19:00 bis 20:55, zur Sonne und von
  ihr weg, Mittag und bedeckt aus großer Höhe). **Nicht geprüft:** von Menschen, die Morgendämmerung, flache
  Wolkendecke (3D-Wolken aus), Gewitterwolke bei tiefer Sonne, Bildfolgen in Bewegung, Velaya.

## Desert worlds

In a desert the sun shines: no clouds of the weather, no rain, storm, gale or fog, no wetness, a light breeze. Weather
started from the menu or the console does nothing there. A world is a desert when its file name contains `DESERT`,
`VARANT` or `WUESTE` (of the installed worlds: `DESERTOFVARANT.ZEN` and `WESTVARANT.ZEN` of Odyssee), or a part of
`[PATCHES] dryWorlds` in `Gothic.ini`. The thin clouds of the game's own sky textures stay.

State: builds; **not tested** in the game.

## Day length

`[PATCHES] dayLength` (menu *Mod-Optionen → Licht, Feuer und Nacht → Licht und Dunkelheit*, starter) sets the hours of sunshine, 8 to 16, the same before and after
13:00; default 14 (6:00 to 20:00). Before, the sun rose at 4:45 and set at 21:33. Routines of the characters and the
change between day and night music keep their own hours. State: seen by the user in play with the default of 14 hours (better than before); other lengths **not tested**.

## Dusk and the moon by day

The direct sun fades over the last hour before sunset (before: within about 17 seconds at the horizon). With moon
phases on, a risen moon is seen pale by day. State: the soft sunrise seen by the user in play; sunset and the moon by day **not tested**.

## Moonlight 🤖

With moon phases on, the moon is a light of its own at night, with shadows (`[PATCHES] moonLight`, menu
*Mod-Optionen → Licht, Feuer und Nacht → Licht und Dunkelheit*, starter; percent, 0 to 200, default 100).

- It comes in after the sun has set and its direct light is gone, and fades in while the sun sinks further; the
  direction of the shadows changes while both give no light. Pale and a little blue, scaled by the lit share of the
  disc, none with the moon below the horizon, taken away by the clouds of the weather like the sun.
- Only the direct light and its shadows follow the moon (software and ray-query shadows, shadow maps, virtual shadow
  maps, water glitter, wet ground, probe bounce). Sky, stars, clouds and the haze stay with the sun.
- Without moonlight (new moon, moon down, 0 percent, moon phases off) nothing is traced or drawn, as before. With it,
  the shadows cost at night what they cost by day.
- Indoors and in caves the shadows keep it out.

State: builds, starter tests pass; Moon shadows at night seen by the user in play; the rest **not tested**. Brightness and colour are estimated, not tuned by eye;
frame time not measured.


## Sun rays 🤖

Rays of light in the air: through tree crowns, doorways, cave mouths and rock gaps, strongest with a low sun and
looking towards it, by night faintly from the moon (`[PATCHES] sunRays`, menu *Mod-Optionen → Himmel und Wetter → Dunst und Sonne*, starter; percent, 0 to
300, default 100, 0 for none). Needs `Radial Fog` in the game's settings, which is on by default.

- **What was there, and why it showed nothing:** the screen-space sun rays and the fog that takes shadows both ran
  only with a shadow map. On the desktop no shadow map resolution is set, and with the software ray traced shadows
  none is needed, so the fog fell back to its plain form and neither ran. Where they did run they were weak: the fog
  samples the way to the far plane in 32 steps, so a tree in front of the sky falls between the steps, and it scales
  with `hazeStrength` (at 40 % about a sixteenth is left).
- **The far shadow layer for the haze:** with the software ray traced shadows and `sunRays` above 0 the far layer
  (about 100 m around the camera, 2048 pixels) is drawn again, for the fog and the rays only. The fog takes shadows
  again, which the code provides for these shadows; in the barn that was checked, fog weather no longer fills the room.
- **Rays in the near air** (`shader/sky/sun_rays.comp`, `sun_rays_blur.comp`, `sun_rays.frag`): at half resolution,
  24 steps along each view ray through that shadow layer, up to 120 m, dense near the camera; a dithered start, taken
  out again by a blur that keeps to the depth; put into the picture at full resolution. Lit air adds light, shadowed
  air takes some from what is behind it, so the open sky keeps its colour and open land gets no veil.
- **Weather:** the clouds of the weather shadow the rays where they shadow the land, so none under a closed deck or in
  rain. Fog weather makes them much stronger, `hazeStrength` a little (half is left at 0 %).
- **Sources:** marching a shadow map with interleaved sampling after Tóth and Umenhoffer, "Real-time Volumetric
  Lighting in Participating Media", Eurographics 2009 Short Papers, doi:10.2312/egs.20091048. Shape of the scattering
  after Henyey and Greenstein, "Diffuse radiation in the Galaxy", The Astrophysical Journal 93, 70 (1941),
  doi:10.1086/144246. Upsampling after Kopf, Cohen, Lischinski and Uyttendaele, "Joint bilateral upsampling", ACM
  Transactions on Graphics 26(3), 2007, doi:10.1145/1276377.1276497. No code was taken from other renderers.
- **Checked by the AI in the game window** (3440x1384, RTX 5070 Ti, software ray traced shadows, haze at 40 %), each
  against the setting at 0: main game, low sun behind a tree; a barn door with the evening sun in it; open land at
  noon towards and away from the sun (no visible difference); overcast and rain (no rays); fog weather; night with
  the moon up (a faint glow); Velaya in the evening towards the sun and away from it. Two frames a second apart with
  a still camera differ by 0.55 % with rays and 0.49 % without.
- **Measured** there, GPU time per frame: rays 0.11 ms, far shadow layer 0.11 ms, screen-space rays 0.12 ms (only
  with the sun near the picture), fog with shadows 0.23 ms more than the plain fog: about 0.6 ms together.
- **Not tested:** by a person in play; while walking and turning (stills only); classic shadow maps; other screen
  sizes and graphics cards; windows (those of the main game are closed pictures, nothing shines through); the
  strengths above 100 % beyond a few stills.
- **Limits:** no rays with virtual shadow maps (no far layer to march) or path tracing; none on Android. Rays between
  the clouds across the land are not made: the march ends at 120 m, and the screen-space rays take the clouds for
  bright sky. The rays do not reach under water. A moon low over the horizon gives none.

## Heat haze and wind on flames 🤖

Hot air rises over fires and what lies behind it wavers; outdoors the wind of the weather bends flames, smoke, sparks
and the hot air (`[PATCHES] heatHaze`, menu *Mod-Optionen → Licht, Feuer und Nacht → Feuer*, starter; percent, 0 to 200, default 100, 0 for no haze).
The wind on flames has no switch of its own: it follows the weather (`weather`, `windStrength`).

- **Where:** over the flames of particle effects (camp fires, hearths, forges, torches, coal, and the flames of
  spells: fireball in the hand, in flight and where it bursts, fire storm, fire rain, burning characters), over lit
  lights with a flame (candles and lamps are meshes with a light, see `VobLight::setHost`), and over the lava of the
  level (world mesh textures with `LAVA` in the name, one column about every 3.5 m; `LAVA_FEST` of Odyssee is lava
  gone solid and has none).
- **Size by kind:** from the height a flame's particles reach, or the kind of the light. A candle gets a thread of
  8 cm radius and 60 cm height that moves the picture by about half a centimetre and is gone by 5 m; a torch 23 cm
  and 1.5 m, seen to about 20 m; a camp fire 43 cm and 2.8 m, seen to 45 m; lava 2.6 m, seen to 60 m. The column
  widens upwards to 2.2 times its foot. Several lights and flames of one fire make one column. A flying fireball has
  little (what flies has its heat behind it), a burst more. The foot of a candle's or lamp's thread is the top of
  its mesh, because the world hangs the light well above the wick.
- **A fire that is out has none:** with `fireRadius` its particles end and its light is dimmed; both are what the
  haze reads. Ice, lightning, wind and healing spells, wisps and ghosts have none: fire is told by the names of the
  effects, because flame textures and the light presets (`FIRESMALL`) are shared with ice, teleports and summons.
- **How** (`common/graphics/heathaze.cpp`, `shader/heat_haze.*`): after the fog the picture is copied once, then a
  box is drawn around every column (at most 96, the nearest). Each pixel takes the point where its view ray comes
  closest to the axis of the column and shifts the picture there by a noise that is fixed in the world and rises with
  the air, so it does not swim when the camera moves. What stands in front of the column is neither shifted nor
  pulled into it (depth of the pixel and of the shifted pixel against the column). Under water there is none.
- **Wind:** the speed is a breath on a calm day (8 cm/s) and up to about 1.8 m/s in the gusts of a gale, with the
  gusts the trees have (`shader/wind.glsl`), along +z as for trees, rain and clouds. The column leans by wind over
  rising speed. Particles of fires (`PfxBucket::classify`) are taken along by the air by and by (0.4 s), so a flame
  keeps its foot and leans from there, smoke drifts away; lights are not moved. What spells throw gets a third of
  it, which does not move the projectile (only its particles) and changes nothing in the game's rules; burning
  characters get all of it.
- **Indoors calm:** no wind in rooms of the level (`World::roomAt`) and under roofs and in caves (`RoofMap`), a
  part of it next to walls (`World::windExposure`).
- **Mods:** none of the installed mods ships a heat haze or an air distortion of its own (their screen blends are
  story fades and drug effects), so nothing is doubled. Their fire effects are covered by name, see the pages under
  [mods/](mods/README.md). Candle flames of the game are animated meshes and do not lean.
- **Sources:** no code or shader was taken from other renderers. Shifting the picture behind hot air by a noise is
  common practice in games; no original paper is cited for it (none was looked up and checked). The noise is a
  plain value noise over the integer hash already used for the rain.
- **Checked by the AI in the game window** (3440x1384, RTX 5070 Ti, SMAA, main game, a hunters' camp near Khorinis
  and a room of a farm house), each on two frames 0.15 s apart and on a pair with the haze at 100 and at 0 while
  the game time was slowed: a camp fire on a calm day and in a gale; a torch on a post on a calm day and in a gale
  (flame and column lean along +z, the foot stays); a candle in a room (a faint thread over the wick, no lean, also
  in a gale); a fireball in the hand, in flight and bursting; a fire storm bursting. With `fireRadius` at 5 the
  deserted torches of the camp went out and left the list of hot places, the occupied camp fire stayed. The
  character and the spit in front of the camp fire stay sharp. The camp fire was also run with TAA and with FSR at
  67 %: the pictures show the same wavering and no blocks or seams. Velaya loads and lists its torches as hot places
  (not looked at further).
- **Measured** there: the pass takes 0.01 to 0.06 ms of GPU time per frame (frame about 6.9 ms), in all of SMAA, TAA
  and FSR. The time on the CPU (gathering the places, the wind on particles) was not measured on its own.
- **Lights of spells at night** (asked for with this work): they have no flame kind, so `flameLightSmall`,
  `flameLightLarge` and `nightBrightness` do not touch them (seen in the list of lights while casting). They are
  small by the data of the game: the fireball has a range of 0.01 cm in the hand and 1 m in flight, and with the
  inverse-square light of this renderer that lights little more than the caster. Left as it is; whether spells
  should light more is a decision of its own.
- **Not tested:** by a person in play; while walking and turning (stills and frame pairs only; with the game time
  slowed, two camera angles 1 degree apart show the wavering on the same things); lava (no level with lava was
  loaded, the base game's save has none in Khorinis); fire rain, pyrokinesis and burning characters; the mods other
  than one load of Velaya; lamps and forges on their own; rain together with the haze; other screen sizes and
  graphics cards; Gothic 1; strengths other than 0 and 100 %.
- **Limits:** the column is a straight, leaning cone: no curl, no trail behind a flying fireball. Fires without
  particles and without a light of a flame kind get none. Lava under a roof of rock is treated like lava in the
  open (a fixed third of the wind). Water and particles drawn before the haze waver with the picture, the flames
  themselves too in their upper part. With TAA or FSR the wavering has no motion vectors, so it is slightly
  smoothed. Not clang-formatted: written in the hand style of the files around it.

## Shimmer over hot ground 🤖

In a hot world the air over the ground the sun has heated wavers (`[PATCHES] heatHaze`, the same percentage as over
flames; 0 for none).

- **Where:** in worlds whose file name contains `DESERT` or `VARANT` (of the installed worlds `DESERTOFVARANT.ZEN`
  and `WESTVARANT.ZEN` of Odyssee). `Gothic.ini [HEAT]`, else `[OPENGOTHIC_HEAT]` in the ini of a mod, overrides it
  per world: `STEM=percent`, the stem being the file name without `.ZEN`, e.g. `WESTVARANT=0` or `MYDUNES=100`.
- **When:** rising from 8 to 12 o'clock, full until 15, gone by 18:30, and only with the sun well up. None under
  clouds, rain, fog or on wet land (for worlds added by hand; a desert has none of these), none in rooms, under
  roofs or under water.
- **What wavers:** the air is taken to be hot in a layer of a few meters over the highest surface of the level
  (`RoofMap`, a height per meter). The longer a view ray runs inside that layer, the more the picture behind it
  moves: far, flat ground and what is seen just above it, up to 300 m along the ray. Nothing closer than 20 m moves,
  little before 40 m. Looking down steeply there is nothing.
- **No mirage:** an inferior mirage on flat ground at grazing angles was tried and taken out again: in five views of
  the dunes of Varant not one pixel met its conditions.
- **How** (`shader/heat_ground.frag`, `common/graphics/heathaze.cpp`): one pass over the whole picture after the fog,
  reading the copy the columns over flames read; 14 samples of the height map per pixel near the horizon, the others
  leave at once. The shift is a value noise on the direction of view that rises with time, up to about 4 pixels of
  1440.
- **Limits:** where the height map knows a rock or a roof, the ground under it counts as covered. The land past the
  border of the level (distant lands) has no height of its own. With TAA or FSR there are no motion vectors for the
  wavering, so it is slightly smoothed. Not on a schedule of the ground's material: a green place in a hot world
  shimmers too.
- **Sources:** no code or shader was taken from other renderers. No paper is cited for the look; none was looked up.
- **Checked by the AI in the game window** (3440x1384, RTX 5070 Ti, stills at 13:30 in `DESERTOFVARANT`, haze at 100
  and at 0): distant bushes, figures and dune crests waver, sand and plants close by do not. The pass takes 0.08 ms of
  GPU time per frame; it is not drawn at 23:30 and not in `NEWWORLD`. **Not tested:** by a person; in motion; while
  aiming; other hours, TAA, FSR, `WESTVARANT`, the override entries.

## Lakes and the wind

Waves and ripples of lakes and ponds follow the wind of the weather: half of what the level sets on a calm day, twice
as much in a gale. The sea keeps its own rule. In- and outflow are not considered: the levels do not say where water
comes from. State: builds; **not tested** in the game.

## The moon in the water

The disc of the risen moon is mirrored in water at night, drawn out into a path by the waves; weaker under clouds and
for a thin moon. Spider webs that a level adds to the picture are blended instead, and water mirrors the night sky as
`nightBrightness` says. The webs no longer glow (seen by the user in play); the mirrored moon is **not tested**.
as much in a gale. The sea keeps its own rule. Flowing water and waterfalls: next section. State: builds;
**not tested** in the game.

## Flowing water and waterfalls 🤖

Part of `waterRipples` and `waterFoam`, no setting of its own.

- **Flowing water** (material of the group water with a moving texture): the ripples drift the way the texture moves
  and no longer follow the wind. The direction is taken per pixel from how position and texture coordinate change
  across the screen, so it also works for water made of objects. Speed of the drift: the same everywhere. Where the
  water falls almost straight down there are no drifting ripples.
- **Waterfalls into still water:** rings spread from the foot of the fall, with choppy water and foam right under
  it, fading with distance. The feet are found at load time from the world mesh (`common/graphics/fallmap.cpp`,
  `shader/water/flow.glsl`): steep polygons with a moving texture, of the group water or with `WFALL`/`WATERFALL` in
  the name, that meet the level of still water. The shader gets the six nearest within 150 m.
- **Which worlds have what** (read from the world files): water of the group water that flows only in the Valley of
  Mines (river) and in the desert of Odyssee; Khorinis, Jharkendar, Velaya and Archolos have none, their streams
  are either still water or not water to the engine. Waterfalls ending in a pond: Khorinis (12 feet), Velaya (same),
  Jharkendar (3), Valley of Mines (30), Archolos (58); none found in the desert of Odyssee.
- **Not implemented:** waterfalls made of objects (vobs) instead of the world mesh; none were found by name in
  Khorinis, Jharkendar and Velaya. Rivers drawn without the water group keep their look. Waves of the mesh are
  unchanged.
- **Cost:** a load-time pass of 1 to 10 ms in its own thread; per water pixel a loop over six entries, more only near
  a fall and on flowing water. Measured (3440x1384, RTX 5070 Ti) at the Khorinis pond: water pass 0.50 ms instead
  of 0.36 ms. Cost on flowing water not measured.
- **Checked by the AI in the game window** (temporary camera hook, not committed): Khorinis pond with and without the
  inflow (foam and choppy water at the foot; the rings are faint in stills); desert river of Odyssee, three places,
  two frames 60 ms apart from above: the ripple pattern moves downstream at about 1 m/s, 0 to 14 degrees off the
  direction of the texture. The direction computed from the world files points downhill on nearly all moving water.
- **Limits:** in the Valley of Mines the river has a second, moving texture drawn over the water, which hides most of
  the ripples. In the clear, shallow desert river the drift is hard to see from a distance.

State: builds; **not tested** by a person, neither in play nor while walking or turning.

## Clear water, sun and moon in water and puddles 🤖

No setting of its own: part of the water, `waterRipples`, the reflections of the game (`zEnvMappingEnabled`) and
`wetness`.

- **Seeing the bottom:** the mirror uses the refractive index of water (1.333; before: 1.52, that of glass), so looking
  down it takes 2 % instead of 4 %. The murk that every water had (at least 12 %) is gone: it now starts at nothing and
  reaches 35 % over long ways. What keeps deep water dark is that the light on the bottom is now also absorbed on its
  way down.
- **Mirror:** with ray queries, what the screen can not show above the water (off screen, behind something) is traced,
  as before under water only; the screen's picture fades into it at all four edges. Waves that turn the mirrored ray
  downward are traced 20 m only. Traced far land fades into the sky colour, roughly like the haze. Without ray
  queries: as before.
- **Cost** (RTX 5070 Ti, 3440x1384, harbour, GPU time): water pass and mirror pass stay within a few hundredths of a
  millisecond of before in the undisturbed runs (before 0.46 and 0.72 ms, after 0.49 and 0.74 ms; measured before the
  last change to the rays of downward waves). Later runs shared the card with other test windows and scatter by up to
  a factor of three; their best pair agrees. Puddles and views from the pond were not measured on a free card.
- **Sun:** a narrower highlight (a round spot on still water, drawn out into a path by waves). Before, its halo was also
  added behind mountains and under clouds; now sun and moon are mirrored only where their light arrives.
- **Puddles:** the sun is a small sharp spot instead of a wide gleam over the whole puddle, the moon's disc is
  mirrored too. Shadowed puddles show neither.
- **Checked by the AI in the game window** (3440x1384, RTX 5070 Ti, main game, stills before and after): the harbour at
  7, 8, 10, 12, 18 and 19:30, a shallow pond at a waterfall, the large pond at the big farm, puddles on the quay with
  the wetness forced on for the test. Clearer: the bottom at the quay. Sun in a puddle and glitter path on the sea
  seen. Looking steeply down with the far shore outside the picture: no breaks in the mirror.
- **Seen and left alone:** a straight diagonal step in brightness on the open sea off the harbour (stills at 10 and
  18 o'clock), there before this change too; cause not looked into.
- **Not tested:** by a person in play; in motion (noise, flicker of the narrow highlight); the moon in water and
  puddles; under clouds and in rain; without ray queries or with reflections off; under water (unchanged apart from
  shared code); mods.
- **Limits:** puddles mirror only what the screen shows, no rays there. The view from below keeps the denser medium
  (1.52) it was tuned with. Traced land is lit more simply than the picture, so a seam can show where the two meet.
  Clouds drawn as volumes (`clouds3d`) are not in the mirrored sky, only the flat deck.
- **Source:** the highlight is the GGX distribution already named in `water_reflection.frag` (Walter et al. 2007). No
  code was taken from other renderers.


## Cloud shadows at the height of the clouds 🤖

With volume clouds the shadow was cut at their base, 1500 m, while they reach higher: the shadow did not lie where
cloud, sun and ground are in one line (seen by the user). It is now cut about three tenths up the layer. The shape
still comes from the flat cloud field, so the rims do not match exactly. State: builds; **not tested**.

## Genaue Wolkenschatten (`cloudShadowExact`, aus) 🤖

Opt-in unter *Himmel* beim Schalter *3D-Wolken*, wirkt nur mit `clouds3d=1`. Die Sonne hinter den Wolken kommt dann
nicht mehr aus dem flachen Feld, sondern aus einer Wolkenschattenkarte (`shader/sky/cloud_shadow.comp`): 512×512
Werte über 5,12 km um die Kamera, je Wert ein Gang zur Sonne durch dieselbe Volumendichte, die das Wolkenbild zeigt
(`shader/sky/clouds_density.glsl`). Verfahren wie beim Wolkenbild: Schneider & Vos, SIGGRAPH 2015; Hillaire,
SIGGRAPH 2016 (volle Angaben in `shader/sky/clouds_march.frag`).

- Die Karte liegt auf dem Wolkenfeld und zieht mit dem Wind. Deshalb wird je Bild nur ein Sechzehntel neu gerechnet,
  ohne dass der Schatten hinter der Wolke zurückbleibt. Nach Sprüngen (Schlafen, Teleport, Wetter von Hand) alles.
- Alle Nutzer des Sonnenschattens der Wolken lesen die Karte: Land, Figuren, Wasser, offenes Meer, Regen, Dampf,
  Sonnenstrahlen.
- Ab etwa 2 km Abstand von der Kamera gilt wieder das flache Feld.
- Gewitterturm und Amboss werfen wie bisher keinen Schatten.
- Sonne tiefer als etwa 3°: die Karte rechnet mit 3°.

State: builds; checked by machine only, **not tested** by a human (2026-12-25, RTX 5070 Ti, 3440×1384, Velaya). Probe:
camera aimed at the sun, what the cloud picture lets through there next to the map value at the same place. Correlation
0.93 to 0.99 (flat field: 0.37 to 0.90) at 100 to 120 places each, in wind, with a moving camera and at a low sun.
Cost of the map: about 0.07 ms per frame, about 0.2 ms for a full update. Not measured: the added cost of sampling it,
phones, night with the moon, April showers.

## The crescent faces the sun 🤖

The lit side of the moon is turned towards the sun as seen on screen, so a thin moon in the dusk lies tilted
(`sun.frag`, `Renderer::drawSunMoon`). State: builds; **not tested**.

## Offenes Meer 🤖

`[PATCHES] openSea` (an; Menü *Mod-Optionen → Wasser und Wind → Wasser*, Starter): Wo das Meer mit der Welt aufhört statt an einem
Ufer, geht es bis zum Horizont weiter. Vorher stand dort eine harte Kante, dahinter der graue Boden des Himmelsmodells.

- **Welche Welten:** die mit mindestens 10 ha Meer auf einer Höhe, dessen Wasser auf mindestens 500 m Länge ins Nichts
  läuft, ohne Land daneben (`common/graphics/coastmap.cpp`). Binnengewässer, die rundum von Land umschlossen sind,
  bekommen keines. Gibt es kein bewegtes Meer, zählt auch stehendes oder ins Mesh modelliertes Wasser (Höhen innerhalb
  von 10 m); so bei der Athanos-Insel von Odyssee. Küstenwellen bekommt solches Wasser weiterhin nicht.
- **Erkannt** (geladen und geprüft): Velaya, Khorinis, Jharkendar (`ADDONWORLD`), Dracheninsel, Minental (Meer an der
  Ostseite), Athanos (Odyssee).
- **Wie:** ein Durchlauf nach dem Wasser (`shader/water/open_sea.frag`) schreibt in die Bildpunkte, hinter denen
  nichts liegt, dasselbe wie das Wasser der Welt: Farbe tiefer See, Wellennormale, Tiefe. Spiegelung von Himmel, Sonne,
  Mond und fernen Inseln, Dunst, Nebel und Regen übernehmen danach die vorhandenen Durchläufe.
- **Übergang zum Himmel:** ein zweiter Durchlauf (`sky.frag` mit `SEA_HAZE`) legt den Himmel nach Entfernung über
  alles Meerwasser, das der Welt eingeschlossen: ab 1 km zunehmend, bei 8 km zu zwei Dritteln, bei Nebel und Regen
  früher. So entsteht zwischen vorhandenem und angefügtem Wasser keine Naht. Örtlicher Zonennebel geht in der Ferne
  in seinen Anteil am Himmel über, tiefe Wolken behandeln das ferne Meer wie freien Himmel.
- **Nur mit Schalter an, auch am Wasser der Welt:** Wo unter dem Wasser gar kein Grund liegt, gilt es als tief und hat
  keinen Uferschaum. Fernes Wasser spiegelt ein weichgezeichnetes Stück Himmel (sonst Klötze und Flecken aus der groben
  Himmelstabelle), und Wolkenschatten im Sonnenglanz laufen zwischen 600 m und 2,5 km aus.
- **Gegen Moiré** (auch ohne Schalter): Die kleinen Kräuselwellen und die lange Dünung werden dort, wo sie auf dem
  Bildschirm klein sind, durch Rauschen verbogen und fleckig verschieden hoch gemacht. Aus wenigen geraden Sinuswellen
  entstand sonst ein regelmäßiges Gitter. Außerdem werden die größeren Wellen ausgeblendet statt hart abgeschnitten
  (`shader/water/coast.glsl`, `gerstner_wave.glsl`). Nah ist das Wasser unverändert. Rest: im hellsten Sonnenglanz
  bleibt ein feines Gewebe sichtbar.
- **Kosten** (RTX 5070 Ti, 3440x1384, GPU-Zeit je Durchlauf, zwei Ansichten aufs Meer): neues Wasser 0,04 bis 0,07 ms,
  Dunst 0,04 bis 0,06 ms, Spiegelungen 0,1 bis 0,3 ms mehr (mehr Wasser auf dem Schirm), Verbiegen der Wellen etwa
  0,06 ms (Einzelläufe). Kein zusätzlicher Speicher.
- **Geprüft von der KI im Spielfenster** (Standbilder, freie Kamera, Schalter aus gegen an): Velaya und Khorinis von
  oben und nah am Wasser; Velaya Mittag, Abend, Nacht, Morgen, Regen, Nebel; Athanos und Minental von oben. Zwei
  Bilder im Abstand von 0,1 s: das angefügte Meer ändert sich weniger als das Wasser der Welt. Starter-Tests bestehen.
- **Nicht geprüft:** von Menschen; Bewegung, Schwenken und Flimmern über die Zeit (nur Standbilder); TAA, FSR, DLSS;
  ohne Ray-Queries; Schwimmen weit draußen; Mond im Wasser; Gewitter und Sturm; Gothic 1; Archolos und andere Mods;
  Android.
- **Grenzen:** nur Bild, kein Wasser für Figuren oder Kollision. Nicht im Pathtracing-Modus, nicht von unter dem
  Meeresspiegel oder unter Wasser. Meere, die aus Objekten statt aus dem Weltmesh bestehen, werden nicht erkannt.
- Nicht mit clang-format formatiert: von Hand im Stil der umliegenden Dateien.

## Dünung vom offenen Meer, Schaumkronen und Schaum 🤖

Teil von `waterCoast` und `waterFoam`, kein eigener Schalter. Stand: baut; von der KI im Spielfenster geprüft
(Velaya, 26.12.2026, RTX 5070 Ti, 3440×1384); **nicht getestet** von Menschen.

- **Dünung zum Festland:** Die Küstenwellen liefen bisher auf das jeweils nächste Ufer zu, um eine kleine Insel also
  ringförmig von allen Seiten. Jetzt kommt die Dünung je Welt aus einer Richtung: vom offenen Wasser zum größten
  zusammenhängenden Land der Welt (`CoastMap::findSwell`, Schwerpunkt des Landes gegen Schwerpunkt des uferfernen
  Wassers). Liegt das Meer rundum (Abstand der Schwerpunkte unter 8 % der Kartendiagonale), bleibt die bisherige feste
  Windrichtung. Laufrichtung in Weltkoordinaten (x, z): Velaya und Khorinis (0,89; −0,46), Jharkendar (0,91; −0,40),
  Dracheninsel (−0,15; 0,99). Das Minental hat stehendes Meer und damit weiterhin keine Küstenwellen.
- **Ankunftszeit statt Uferabstand:** Für jede Zelle der Küstenkarte wird gelöst, wann eine gerade Wellenfront, die
  an der Luvseite der Karte startet, dort ankommt (Eikonalgleichung wie bisher, Zhao 2005, jetzt von der See her;
  `CoastMap::arrival`). Land lässt nichts durch. Die Front biegt daher um Inseln und Landspitzen, schließt sich
  dahinter wieder und dreht im Flachen zum Ufer, weil sie dort langsamer läuft. Ein Wellenkamm liegt dort, wo Uhr
  minus Ankunftszeit ein Vielfaches der Periode ist. Brechen, Schaumfront und Höhe hängen wie bisher an der Tiefe.
- **Windschatten:** Hinter Land ist die See ruhiger (`CoastMap::exposure`): Schatten gegen die Dünungsrichtung und
  je 15° und 30° daneben, der sich über 1,5 km offenes Wasser wieder füllt; im Schatten bleibt ein Drittel der
  Wellenhöhe. Vor dem Kartenrand läuft der Schatten aus, damit zum angefügten offenen Meer keine Naht entsteht.
- **Seen, Flüsse, Teiche:** unverändert. Wasser auf Meereshöhe, das keine Welle von außen erreicht (Becken hinter
  einer Barre), behält die alten Wellen zum nächsten Ufer.
- **Kräuselwellen und lange Dünung** laufen mit der neuen Richtung (die Kräuselwellen in der nächsten von acht festen
  Richtungen). Der Schub beim Schwimmen (`waveSwim`) folgt denselben Wellen (`CoastMap::wave`). Seit dem 27.12. schieben sie den schwimmenden Helden auch im
  Stillstand mit, in der Brandung mit höchstens 55 cm/s (nicht beim Tauchen); im Spiel noch nicht erprobt.
- **Schaumkronen** (`whitecaps` in `shader/water/coast.glsl`): Windgetrieben. Die Windstärke wird aus Seegang und
  Wetterwind geschätzt (2 m/s an einem ruhigen Tag bis etwa 20 m/s im Sturm; eigene Annahme, nicht gemessen). Der
  Anteil weißer Fläche folgt W = 3,84·10⁻⁶·U^3,41 (U Wind in m/s; Monahan & O'Muircheartaigh 1980,
  doi:10.1175/1520-0485(1980)010<2094:OPLDOO>2.0.CO;2, Titel und Formel an Crossref und der Zusammenfassung geprüft),
  hier mit dem Faktor 4, weil auch der zerfallende Schaum mitzählt. An einem ruhigen Tag ab Werk gibt es keine; mit
  `seaStrength=200` einzelne; im Sturm viele. Ein Kamm bricht auf einigen Metern Breite für einige Sekunden; der
  Schaum bleibt auf dem Wasser liegen, öffnet sich zum Netz, zerreißt und ist nach etwa zehn Sekunden weg. Ab starkem
  Wind kommen Schaumstreifen in Windrichtung dazu. Die Zeiten für Brechen und Zerfall sind nach Augenmaß gewählt,
  ohne Quelle. Im geschützten Wasser und im Flachen gibt es keine; dort bricht die Brandung.
- **Schaum liegt am Kamm** (nach Rückmeldung aus dem Spiel, 26.12.): Eine Schaumkrone war bis 13 m breit, aber bis
  38 m in Laufrichtung lang, lag also als Streifen quer zu den Kämmen. Jetzt bricht ein Kamm auf 12 bis 32 m Breite
  über 7 bis 16 m Weg; das Band liegt am Kamm. Außerdem liefen die kurzen Wellen des Wassermaterials (die Züge, die
  man am deutlichsten sieht) in festen Weltrichtungen, in Velaya der Dünung entgegen, auf der Dracheninsel quer zu
  ihr. Auf dem Meer sind sie jetzt mit der Dünung gedreht (`seaChopTurn`, auch für die Höhe der Schwimmenden).
  Seen und Teiche unverändert. Von der KI im Spielfenster angesehen (hoher Standpunkt beim Wrack, offenes Meer von
  oben, je vier Bilder): die Bänder liegen an den sichtbaren Kämmen. **Nicht getestet** von Menschen.
- **Keine Schaumkronen im Lee:** Im Windschatten von Land und in Buchten entstehen keine (Übergang weich: unter 45 %
  Offenheit der Küstenkarte keine, ab 80 % alle). Die Brandung am Ufer schäumt dort schwächer (ein Viertel statt
  knapp der Hälfte). Weit hinter einer Insel, wo der Schatten nach 1,5 km offenem Wasser ausläuft, gibt es wieder
  welche. Von der KI im Spielfenster angesehen (Bucht hinter den Inseln beim Wrack, Insel mit dem Felsbogen von oben
  und von der Luvseite). **Nicht getestet** von Menschen.
- **Brandung breiter und schäumender** (Wunsch vom 26.12.): Der Kamm beginnt früher zu schäumen (ab 60 % statt
  75 % der Höhe, die das flache Wasser zulässt), die Schaumfront ist breiter, und zwischen zwei Brechern bleiben
  Fetzen des letzten liegen. Neu ist Schaum am Fuß steiler Ufer (Felsen, Kaimauern), wo nichts vorher bricht: Er
  kommt mit jedem Kamm und vergeht bis zum nächsten. Buchten gelten erst später als geschützt (ab 35 % Wasser im
  Umkreis von 80 m volle Wellen, vorher 45 %). Im Lee bleibt alles schwach. Mit der neuen Seegangsskala (100 % ist
  das alte 200 %) bricht es an offenen Stränden auch an ruhigen Tagen; ein ruhiger Tag ab Werk hat jetzt einzelne
  Schaumkronen. Nur in der Vorschau außerhalb des Spiels angesehen; im Spiel **nicht angesehen**.
- **Wand beim Schwimmen behoben:** Ob Wasser als von unten gesehen gezeichnet wird, entschied allein die Höhe. Mit
  dem stärkeren Seegang liegen die Kämme über dem Auge eines Schwimmers und bekamen Aussehen und Spiegelung der
  Unterseite: eine flache, durchscheinende Wand hinter einer geraden Linie. Jetzt entscheidet die Seite der
  gezeichneten Fläche (`main.frag`), in der Spiegelung die Wasseroberfläche am Auge (`water_reflection.frag`).
  Im Spiel **nicht angesehen**.
- **Brechende Küstenwellen** (`coastWaves` und `plunging` in `shader/water/coast.glsl`, für Schwimmende
  `CoastMap::wave`): Im flacher werdenden Wasser neigt sich der Kamm nach vorn (steile Front, langer Rücken). Ob er
  nur überschäumt oder überschlägt, folgt aus Tiefe und Bodenneigung: Brecherkennzahl ξ = Neigung/√(H/L₀)
  (H Wellenhöhe, L₀ Wellenlänge im Tiefen), Battjes, „Surf Similarity“, Proc. 14th ICCE (1974), 466–480,
  doi:10.9753/icce.v14.26. Die Neigung ist die eines gleichmäßigen Strands, auf dem die Welle so lange zum Ufer
  braucht wie nach der Küstenkarte. Beim Überschlagen wird zuerst die Lippe weiß, dann die ganze Front bis ins Tal,
  und die Welle verliert bis zu 30 % Höhe. Nur abschnittsweise (Flecken von etwa 10 m, je Welle andere) überschlägt
  ein Kamm kräftig, dazwischen schäumt er nur. Auf dem letzten Meter Tiefe läuft das Wasser schnell auf und langsam
  ab. Die Schwellen und Stärken sind nach Augenmaß gewählt. Die Wasserfläche bleibt eine Höhenfläche: Ein wirklich
  überhängender Kamm und Gischt fehlen. Kein eigener Schalter (`waterCoast`, `seaStrength`, `waterFoam`).
  Von Menschen **nicht getestet**.
- **Mehr Wellen bei hohem Seegang** (`windSea` in `shader/water/coast.glsl`, für Schwimmende `CoastMap::wave`):
  Über `seaStrength=100` kommen bis zu elf kürzere Wellenzüge hinzu (14 m bis 1,2 m, um 9° bis 80° gegen die Dünung
  gedreht, so dass sie sich kreuzen), linear mit der Einstellung, voll bei 300. Bei 100 und darunter bleibt alles beim
  Alten. Höhe zu Länge je 1 : 71 (Spitze 1 : 140), Längen, Winkel und Höhen nach Augenmaß. Kürzere Züge als ein
  Bildpunkt fallen weg, auf dem fernen Netz heben sie es nicht mehr. Von Menschen **nicht getestet**.
- **Schaum ohne gerade Kanten:** Die Schaumkronen wurden am Rand ihrer Zelle und am Kamm gerade abgeschnitten und
  lagen als Rechtecke da. Jetzt endet jeder Fleck vor dem Zellrand, und Ränder, Zellen, ferne Striche, Streifen und
  die Flecken der Brandung sind durch mehrstufiges, gedrehtes Rauschen zerrissen (`rimNoise`). Von der KI im
  Spielfenster angesehen (Insel vor dem Hafen von Khorinis, von oben und flach), **nicht getestet** von Menschen.
- **Schwerer Seegang und flache Ufer:** Die Höhe, mit der eine Welle am Wasserrand ausläuft, wuchs mit dem Seegang
  ohne Grenze (bei Seegang 6 gut 50 cm über Land bis 90 cm Höhe). Jetzt höchstens 27 cm, wie beim alten Höchstwert.
  Anlass: gelbe Funken „über dem Meer“ vor Velaya. Das ist `TREASURE_GLOW.pfx` der Mod auf der Insel bei
  (−19762, −572, 4022), 1,3 m über dem Meeresspiegel; das Land dort liegt nur gut einen halben Meter über dem Wasser
  und verschwindet vom Kai aus hinter der hohen Dünung. Die Dünung selbst (bei Seegang 6 bis 2,5 m) ist unverändert.
- **Ferne Schaumflecken weich:** Wo ein Bildpunkt einen halben Schritt und mehr misst, ist ein Schaumfleck ein Schleier,
  der zur Mitte weißer wird, statt einer flachen weißen Form mit harter Kante. Vorschau außerhalb des Spiels; im
  Spiel **nicht angesehen**.
- **Fern und im angefügten offenen Meer:** Das offene Meer zeichnet Schaum jetzt mit denselben Funktionen wie das
  Wasser der Welt (`shader/water/foam.glsl`). Wo eine Schaumkrone kleiner als ein Bildpunkt wird, bleibt ihr
  Flächenanteil als leichte Aufhellung. Die Stellen sind zufällig je Kamm und Zelle verteilt, nicht gekachelt.
- **Schaum als Stoff:** frischer Schaum ist geschlossen und dick; älterer öffnet sich in ein Netz mit Maschen von ein
  bis drei Metern, darunter Löcher geplatzter Blasen in drei Größen; zwischen den Löchern häuft er sich zu Wülsten.
  Aus der Dicke entsteht eine Neigung, an der das Licht hängt, dazu kleine Glanzpunkte; dünner Schaum ist grauer und
  durchscheinend. Unter frischem Schaum ist das Wasser milchig grün (untergemischte Luft). Spiegelung bleibt unter
  Schaum aus wie bisher. Schräg gesehene Flächen behalten ihre Struktur länger (bisher wurde Schaum schon wenige
  Schritte entfernt zum gleichmäßigen Schleier).
- **Am Strand:** Auf der letzten Handbreit Wasser liegt nach jedem Kamm ein Schaumsaum, der dünner wird, während das
  Wasser zurückläuft. Schaum, der auf trockenem Sand liegen bleibt, gibt es nicht: gezeichnet wird nur auf Wasser.
- **Nacht:** Schaum, das Eigenleuchten des Wassers (gestreutes Licht) und im Wasser gespiegeltes Land nahmen das
  feste Nachtlicht ungekürzt, während das Land es mit `nightBrightness` skaliert bekommt. Dadurch war das Meer nachts
  heller als Land und Himmel, und Schaum stach bläulich weiß heraus. Jetzt gilt dieselbe Skalierung (eigene Commits
  auf dem Zweig `water-night`, auch ohne die Wellenarbeit nutzbar). Mondlicht auf Schaum und der gespiegelte Mond
  hängen wie bisher an Mondstand, Phase und Bewölkung. Von der KI an drei Nachtbildern angesehen, **nicht getestet**
  von Menschen.
- **Punktraster behoben:** Die Streifenrichtung des Schaums nahm die Wassertiefe aus dem Tiefenpuffer, der von
  Bildpunkt zu Bildpunkt rauscht; aus der Nähe zerfiel der Schaum auf dem Meer in ein Raster aus Strichen. Auf dem
  Meer kommt die Tiefe jetzt aus der Küstenkarte. Seen und Teiche nehmen weiter den Tiefenpuffer (nicht angesehen).
- **Geprüft von der KI im Spielfenster** (freie Kamera, Seegang und Wind von Hand gesetzt, Standbilder und Folgen von
  4 bis 8 Bildern bei stehender Kamera): Inseln beim Wrack vor Velaya von oben und schräg (Brandung nur an der
  Seeseite, keine Ringe mehr); Brandung an einem Strand aus Augenhöhe und nah (Front läuft zum Ufer, Schaumsaum am
  Wasserrand); offenes Meer bei Seegang 1,05, 2,0, 2,2 mit Wind 0,8 und 3 mit Wind 1 (keine, einzelne, viele, dichte
  Schaumkronen; Zerfall über die Bildfolge); Abend 20:10 und Nacht 23:30 (Wasser und Schaum nachts so dunkel wie das
  Land). Bilder: `wave-shots/` im Spielordner.
- **Kosten** (GPU-Zeit je Bild, alle Durchläufe, `waterFoam=1` gegen `waterFoam=0`, je ein Lauf): Gewitter auf
  offenem Meer +0,39 ms, dasselbe von oben +0,45 ms, Brandung am Strand +0,43 ms, Inseln von oben +0,38 ms, beim
  Wrack +0,19 ms, ruhiger Tag auf offenem Meer +0,01 ms. Das ist aller Schaum, alter und neuer zusammen; der Stand
  vor dieser Arbeit wurde nicht gegengemessen.
- **Nicht geprüft:** von Menschen; bewegte Kamera (Flimmern beim Gehen und Schwenken); TAA, FSR, DLSS; GTX 1660;
  Khorinis, Jharkendar und Dracheninsel im Spiel (nur die Karten außerhalb des Spiels); Schwimmen und `waveSwim`;
  Regen; Mond im Wasser; Seen und Teiche.
- **Speicher:** Die Küstenkarte hat 12 statt 8 Byte je Zelle (Velaya, Khorinis: 4,4 MB statt 2,9 MB). Aufbau der
  Karte beim Laden: etwa 80 ms statt 50 ms (ein Kern, Velaya).
- Nicht mit clang-format formatiert: von Hand im Stil der umliegenden Dateien.

## Schäfchenwolken regelbar, ab Werk aus 🤖

`[PATCHES] fleeceClouds` (0 bis 100 %, Voreinstellung 0), Seite *Himmel und Wetter → Wolken*. Die hohe Schicht kleiner Tupfen wirkte auf
den Nutzer fremd für Gothic. **Nicht getestet.**

## Weiche 3D-Wolken 🤖

`[PATCHES] cloudSoft` (0 bis 100 %, Voreinstellung 50, vom Nutzer nach Vergleichsbildern gewählt), Seite *Himmel und Wetter → Wolken*, wirkt nur mit `clouds3d=1`: weichere Ränder,
weniger reines Weiß, mehr von der Himmelsfarbe, ferne Wolken gehen früher im Dunst auf
(`shader/sky/clouds_march.frag`). Die flache Decke und die Wolkenschatten bleiben unverändert. **Nicht getestet.**

## Regenbogen ohne Fuß 🤖

Der Bogen läuft zum Horizont hin aus und wird vor Gelände nicht mehr gezeichnet (vom Nutzer bemängelt). **Nicht
getestet.**

## Weichere Ränder des Graupels 🤖

Am Rand überdachter Flächen lag die Schicht mit scharfer Kante. Jetzt wird die Dachkarte im Umkreis von gut einem Meter
befragt (mit verrauschten Orten), und zum Dach hin löst sich die Schicht in Flecken auf. **Nicht getestet.**

Figuren und was sie tragen (Bogen, Waffen, angehängte Teile) nehmen keinen Graupel an: angehängte Meshes bekommen
eigene Zeichengruppen mit derselben Körper-Marke wie die Figur selbst (`Material::carried`, `BK_BODY`). Die frühere
Aussparung im Umkreis von 80 cm um jede Figur ist entfernt; sie schnitt am Hang oder an Stufen einen Halbkreis ohne
Graupel in den Boden. **Nicht von einem Menschen getestet.**

Funken und Glut treiben nur noch mit einem Viertel dessen, was der Wind den Flammen gibt. **Nicht getestet.**

## Spuren im Graupel 🤖

`[PATCHES] footprints` (an; Menü *Mod-Optionen → Wasser und Wind → Wind und Nässe*, Starter). Menschen und Tiere, die durch liegenden
Graupel gehen, hinterlassen Spuren: Der Grund kommt durch, ist dunkler als sonst (am stärksten unter der Kante auf der
Sonnenseite), darum ein schmaler Saum aus hochgedrückten Körnern. Stiefel bei Menschen, Orks und Skeletten, Pfoten mit
Zehen bei allem anderen, Größe nach der Höhe des Beckens.

- **Wo die Schritte herkommen:** aus den Fußknochen (bei Vierbeinern auch den Vorderpfoten): Ein Fuß, der nach dem
  Schwung wieder langsamer ist als der Körper, ist aufgesetzt. Nur im Umkreis von 30 m um die Kamera, nicht in der Luft,
  beim Fallen oder Schwimmen. Was keine Fußknochen hat (Sumpfhai, Sumpfdrohne) oder fliegt, und Fleischwanzen, hinterlassen nichts.
- **Unter Dächern und im Wasser** gibt es keine Schicht und damit keine sichtbare Spur.
- **Vergehen:** nach zweieinhalb bis dreieinhalb Minuten, früher, wenn neuer Graupel sie füllt (ein Drittel einer vollen
  Decke genügt), und mit der schmelzenden Schicht. Sie werden nicht gespeichert.
- **Technik:** `common/graphics/footprints.cpp` merkt sich die Spuren in einem Raster von 128 × 128 Zellen zu 50 cm mit
  je sechs Plätzen, das sich alle 64 m wiederholt; `shader/lighting/hail.glsl` liest je Bildpunkt eine Zelle. Kein
  Scrollen, keine Textur.
- **Kosten** (RTX 5070 Ti, 3440x1384, eine Szene auf Velaya): Prozessor 0,02 bis 0,03 ms je Bild; auf der
  Grafikkarte im Wechsel mit und ohne Nachschlagen nicht vom Rauschen zu trennen (Spiegelungs-Durchlauf), rund
  0,02 ms im Durchlauf davor. Ohne Graupel wird nichts verfolgt und außer einem leeren Puffer von wenigen Byte nichts
  angelegt; mit Spuren 3 MB Grafikspeicher je Bild im Flug.
- **Geprüft von der KI im Spielfenster** (Velaya, Graupel und Tageszeit durch einen vorübergehenden Testeingriff
  erzwungen, Standbilder): Stiefelspuren der laufenden Heldin, Pfotenabdrücke mit Zehen von Tieren. Mit ZenKit
  gelesen: Die Skelette der Tiere des Hauptspiels haben die benutzten Fußknochen.
- **Nicht getestet:** von Menschen; Bewegung mit TAA/FSR; Vergehen nach Zeit, Auffüllen und Schmelzen; unter Dächern
  und am Wasser; ob Menschen und Tiere in allen Gangarten jeden Schritt setzen; Größe der Abdrücke je Tierart;
  andere Mods; ältere Grafikkarten.
- **Grenzen:** keine Höhe (kein Tiefschnee), keine Schleifspuren von Liegenden; wer außerhalb der 30 m geht, hinterlässt
  nichts, auch wenn man später hinkommt.

### Spuren im Schnee der Welt 🤖

Dieselben Spuren entstehen auch ohne Wetter auf dem Schnee der Welt, mit demselben Schalter `footprints`.

- **Was als Schnee gilt:** Flächen der Materialgruppe `SNOW` (im Spiel auch für Schrittgeräusch und Staub). Im
  Hauptspiel nur die Eisregion im Minental (`OLDWORLD.ZEN`): `OW_ICEDRAGON_SNOW_03`, `OW_ICEDRAGON_GROUND_01`,
  `OW_ICEDRAGON_TRANS_11`, `OW_ICEDRAGON_ICECAVE_01` (vereister Höhlenboden). Ebenso in der Odyssee
  (`MODOLDWORLD.ZEN`) und in den geprüften Mods, die das Minental mitbringen. Kein Schnee in der Neuen Welt,
  Jharkendar, auf der Dracheninsel und in Velaya. Nicht dabei: die gefrorenen Seen (`..._LAKE_01`), verschneiter Fels
  (`..._MOUNTAIN_*`) und der Übergang `..._TRANS_01` (Gruppe `EARTH`). Gelesen mit ZenKit aus den Welten; Archolos ist
  nicht geprüft.
- **Bild:** eingedrückt: blau abgeschattet, stärker an der Kante zur Sonne, mit feinem Schattenrand. Etwas größer als
  im Graupel und sichtbar für 6 bis 8 Minuten. Keine Höhe.
- **Technik:** Das Material markiert die Fläche in den untersten Bits der G-Buffer-Normale (`SurfaceSnow`). Verfolgt
  wird nur, wenn im Umkreis von 60 m Schnee liegt (Raster aus 20-m-Zellen, `RoofMap::snowNear`) oder Graupel. Beim
  Verlassen sind die Spuren vergessen.
- **Kosten:** der zusätzliche Durchlauf, solange Spuren im Schnee liegen, rund 0,04 ms je Bild (RTX 5070 Ti,
  3440x1384, trockenes Wetter).
- **Geprüft von der KI im Spielfenster** (Hauptspiel, Eisregion, Held per vorübergehendem Testeingriff dorthin
  gesetzt und laufen gelassen, Standbilder): Stiefelspuren im Wechsel, keine Spuren auf dem gefrorenen Wasser.
- **Nicht getestet:** von Menschen; Bewegung mit TAA/FSR; Regen oder Graupel auf Schnee; die Eishöhle aus der Nähe;
  Aussehen der Pfotenabdrücke im Schnee; Mods.


Die genauen Wolkenschatten sind jetzt voreingestellt (`cloudShadowExact=1`): Der Nutzer hat im Spiel gesehen, dass
Wolke und Schatten damit passen (25.12.2026). Nacht, Gewitter und Kosten auf der GTX 1660 sind nicht geprüft.

Die Skala des Mondlichts ist halbiert (Wunsch des Nutzers): 100 % ist jetzt halb so hell wie zuvor, 200 % entspricht
den früheren 100 %. **Nicht getestet.**

Ebenso ist die Skala der Nachthelligkeit halbiert: 200 % entspricht der Nacht des Spiels (früher 100 %). 0 % bleibt 0.
**Nicht getestet.**

Beide Skalen (Mondlicht und Nachthelligkeit) sind ein zweites Mal halbiert: 200 % ist die Hälfte dessen, was anfangs
100 % waren. **Nicht getestet.**

## Längere Dämmerung, keine Sonne im Wasser vor ihrem Aufgang 🤖

`[PATCHES] duskLength` (100 bis 300 %, Voreinstellung 200), Seite *Licht, Feuer und Nacht → Licht und Dunkelheit*: Dämmerung und Morgengrauen dauern so viel
länger. Und das Wasser spiegelt die Sonne nur noch, solange sie über dem Horizont steht (orange Flecken vor dem
Aufgang, vom Nutzer gesehen). **Nicht getestet.**

Regen, Wolken, Wind und Gewitter klingen jetzt zweieinhalbmal so langsam ab, wie sie aufziehen (vom Nutzer nach einem
Gewitter gewünscht). **Nicht getestet.**

Wind- und Regengeräusch werden über etwa drei Sekunden ein- und ausgeblendet; die Dämpfung der Weltgeräusche hinter
Wänden gleitet statt zu springen. **Nicht getestet.**

## Keine Vögel bei Nacht 🤖

Die Vogelklänge der Welt (`bird_*`, `crow_*`, „Birds“-Schleifen) schweigen von der Zeit, zu der die Fackeln angehen, bis
zum Morgengrauen; Eulen und anderes bleiben. **Nicht getestet.**

## Stärkerer Seegang

`seaStrength` reicht jetzt bis 300 %, und 100 % sind so hoch wie früher 200 % (oben genannte Werte dieses Schlüssels
sind nach der alten Skala). **Nicht getestet.**

### Kein Niederschlag unter Dach und Fels

Regenstreifen, Graupelkörner, Regenschleier und Regenbogen (`shader/sky/rain.frag`) fragten die Dachkarte nicht. In
Höhlen ohne eigenen Raum im Level und in Gebäuden ohne Raum (Leuchtturm in Velaya) regnete und graupelte es deshalb.
Jetzt wird jeder Tropfen und jedes Korn an seinem eigenen Ort befragt: hinter einem Höhlenmund oder einer Tür fällt es
weiter, diesseits nicht. Nasse und weiße Flächen und Dampf fragten die Karte schon vorher. Grenzen: Die Karte kennt nur
das Weltmesh (keine VOBs) und eine Höhe je Meter; unter Baumkronen aus dem Weltmesh fällt nun auch nichts, so wie der
Boden dort schon trocken bleibt. Das Regengeräusch richtet sich weiter allein nach den Räumen des Levels.
**Nicht von einem Menschen getestet, auch kein Testlauf im Spiel.**

## Graupel und Nässe bei Nacht

Die Spiegelung des Himmels auf nassen Flächen und das Weiß des Graupels folgen jetzt der Nachthelligkeit (bei 0
bleibt vom Weiß ein Drittel). Das Mondlicht selbst ist unverändert. **Nicht getestet.**

## Schritte bei Wetter 🤖

`[PATCHES] weatherSteps` (an; *Mod-Optionen → Wasser und Wind → Wind und Nässe*, beide Starter). Held und Figuren klingen bei Schritt,
Lauf, Drehen, Schleichen und beim Aufkommen nach Sprung oder Sturz nach dem, was das Wetter hinterlassen hat. Weder das
Spiel noch Velaya haben Klänge für Schnee oder Matsch, es werden nur vorhandene benutzt:

| Boden | Klang | Bedingung |
|---|---|---|
| liegender Graupel | Sandschritt (`RUN_SAND`, `SNEAK_SAND`, `TURN_SAND`) | wo die Schicht gezeichnet wird |
| Schnee der Welt (Materialgruppe `SNOW`) | ebenso | immer; bisher stumm, weil `RUN_SNOW` nirgends definiert ist |
| Pfütze | Wasserschritt (`…_WATER`), etwas leiser | wo eine Pfütze steht |
| durchnässte Erde | Erdschritt und leise ein Wasserschritt darunter | nasser Boden der Gruppe `EARTH` |

- Unter Dach und Fels bleibt alles beim Alten; Waten in Wasserflächen (auch mit Seerosen) ebenfalls.
- Die Orte von Pfützen und Graupel rechnet `common/world/weatherground.cpp` mit denselben Formeln wie die Shader
  `wetness.glsl` und `hail.glsl` nach; wer dort etwas ändert, muss es hier nachziehen. Die Helligkeit der Textur
  (sie verschiebt Pfützenränder ein wenig) kennt die CPU nicht.
- Offline an Velaya geprüft (Höhle und Leuchtturm trocken, freier Boden mit Pfützen und Graupel).
  **Im Spiel nicht getestet, nicht angehört.**

Bei Sturm (ab etwa 12 m/s Wind) reißen Schaumkronen auch in Küstennähe über tiefem Wasser auf, nicht nur die Brandung.

## Nebel bleibt am Ort 🤖

`[PATCHES] localFog` (0 aus, Standard; Menü *Mod-Optionen → Himmel und Wetter → Dunst und Sonne*, beide Starter).

- **Vorher (und bei 0):** Die Nebelzonen (`zCZoneZFog`) um die **Kamera** bestimmen den Nebel des ganzen Bildes. Von außen
  ist ein Sumpf klar, beim Betreten sinkt die Sichtweite überall.
- **Mit 1:** Für jeden Bildpunkt zählt nur das Stück des Sehstrahls, das durch die Kästen der Zonen läuft, mit denselben
  weichen Rändern (`inner_range_percentage`). Die Dichten gelten wie bisher für das Quadrat der Entfernung: Aufaddiert
  wird ihre Wurzel entlang des Weges, danach quadriert. In der inneren Zone sieht Nahes daher aus wie vorher.
- Überlappende Zonen werden wie bisher gemittelt, die sehr großen Zonen, die den Nebel wieder wegnehmen, ebenso. Die
  eingefärbte Standardzone gilt weiter überall. Der Himmel verschwindet nur so weit, wie der Weg durch die Zone es
  trägt: Nach oben aus einem Sumpf sieht man durch eine flache Schicht.
- Von außen nimmt ein Nebel höchstens drei Viertel von dem, was dahinter liegt, auch vom Himmel; die Kästen sind
  hunderte Meter lang und wären sonst eine einfarbige Wand. Mit dem Weg der Kamera in die Zone wird daraus alles.
  Eine ferne Nebelbank ist außerdem blasser (bei 150 m halb, für die Luft davor) und heller als von innen.
- Höchstens 16 Zonen je Bild, die nächsten; die letzten davon blenden weich ein. Unter Wasser kein Zonennebel, wie bisher.
- Automatisch geprüft: Auswahl der Zonen (`tests/zonefog`).
- Von der KI an Standbildern geprüft (Hauptspiel, 3440x1384, Mittag, klar): Jharkendar-Sumpf, Sumpf im Xardas-Tal,
  Sumpf im Minental, je mit 0 und 1. Von innen praktisch gleich. Von außen ist die Bank in Jharkendar und im Xardas-Tal
  deutlich, im Minental unter dem dortigen Ferndunst kaum zu sehen. Nicht bewegt und von keinem Menschen geprüft.
- Kosten (RTX 5070 Ti, 3440x1384, Median über 180 Bilder): Durchlauf „Zone fog“ 0,15 bis 0,29 ms, ohne Schalter
  0,04 ms in der Zone und nichts außerhalb.
- **Grenzen:** Durchsichtige Flächen und Partikel werden nach der Tiefe dahinter benebelt. Die Kästen der Welten sind
  grob gesetzt; ein großer Kasten ist von außen als Nebel auch dort zu sehen, wo er über den Sumpf hinausreicht.
  Die Schwaden haben keine eigene Struktur.

