# Mods spielen: was dieser Zweig ergänzt

Der Zweig `mods` baut auf [Solessfir/OpenGothic](https://github.com/Solessfir/OpenGothic) auf. Ziel ist, mit Spine
installierte Mods für Gothic II und *The Chronicles of Myrtana: Archolos* unter Linux zu spielen. Du brauchst eigene
Kopien der Spiele und Mods; das Repository enthält keine Spieldaten.

Stand 23.12.2026. Vieles ist nur auf Testbildern oder durch direkten Aufruf der Mod-Funktionen geprüft, nicht durch
längeres Spielen.

Befunde zu den einzelnen Mods: [mods/README.md](mods/README.md).

## Starten

- `-overlay <Ordner>` legt einen Mod-Ordner (`Data`, `System`, `_work`) über das Spiel, mehrfach möglich.
- `python3 scripts/modstarter.py` (PySide6) oder die Qt-Anwendung in `tools/modstarter`:

  ```sh
  cmake -S tools/modstarter -B build-modstarter -DCMAKE_BUILD_TYPE=Release
  cmake --build build-modstarter --parallel
  build-modstarter/opengothic-modstarter
  ```

  Beide nutzen dieselbe Konfiguration (`~/.config/opengothic/modstarter.json`). Jede Mod bekommt einen eigenen
  Arbeitsordner für Spielstände und `Gothic.ini`; vor jedem Start werden die Spielstände gesichert. `freeze` kopiert
  den aktuellen Build beiseite, damit während des Spielens weitergebaut werden kann.
- **Eigene Mods:** Jeder Ordner `<Arbeitsordner>/mods/<Name>/` mit `System/<Mod>.ini` und `_work/Data` steht in beiden
  Startern als „Eigene Mod“, ohne Eintrag in der Konfiguration. Er wird wie mit `-overlay` über die erste
  Installation von Gothic II gelegt. Titel und Version kommen aus `[INFO]`, `[OPENGOTHIC_FORCE]` gilt, Spielstände
  liegen in `<Arbeitsordner>/<Name der Ini>/`. KI-erstellt, mit den Tests der Starter geprüft, noch von keinem
  Menschen getestet.
- Ein AppImage mit Spiel und Modstarter für andere Linux-Rechner: [docs/appimage.md](appimage.md) (KI-erstellt,
  noch nicht von einem Menschen getestet).

## Grafik aus anderen Mods

Im Starter steht bei jeder Mod unter „Grafik aus anderen Mods“ (Python-Starter: Knopf gleichen Namens), was andere
installierte Mods für sie haben. Ankreuzen genügt, das Paket wird beim nächsten Start gebaut.

| Auswahl | Was übernommen wird |
|---|---|
| Bäume und Pflanzen | ersetzte Baum-, Busch- und Pflanzenmodelle (am Namen erkannt) mit ihren Texturen |
| Alle Modelle | alle ersetzten starren Modelle (`.MRM`: Häuserteile, Möbel, Gegenstände) mit ihren Texturen |
| Alle Texturen | alle ersetzten Texturen, auch Boden, Wände, Oberfläche und Ladebilder |

- Nie übernommen: Skripte, Welten, Dialoge, Töne, Schriften, Animationen und Figuren-, Tier- und Morph-Modelle
  (`.MDM`, `.MDL`, `.MMB`). Texturen für solche Modelle, die die Quelle geändert hat, bleiben ebenfalls weg, weil sie
  auf dem alten Modell falsch säßen.
- Nur Ersatz: Was die Ziel-Mod und das Grundspiel nicht kennen, wird nicht gebraucht.
- Was die Ziel-Mod selbst ersetzt, behält sie. „Auch ersetzen, was diese Mod selbst mitbringt“ hebt das auf.
- Bei zwei Quellen mit derselben Datei zählt die mit dem früheren Kurznamen (`modstarter.py list`).
- Eine geteilte Textur (etwa Rinde oder Holz) ändert sich überall, wo sie benutzt wird. Ausgetauschte Modelle ändern
  auch die Kollision.
- Kommandozeile: `modstarter.py graphics <Mod>` zeigt das Angebot, `graphics <Mod> <Quelle> plants,textures|off` wählt,
  `graphics <Mod> override on|off`.
- Technik: `<Arbeitsordner>/<Mod>/gfxpack/Data/graphics.vdf`, mit `-overlay` darübergelegt und auf 2037 datiert, damit
  OpenGothic es allen Archiven vorzieht. Die Originale werden nur gelesen. Das Paket ist eine Kopie fremder Dateien:
  nur zum eigenen Spielen, nicht weitergeben.

KI-erstellt, mit den Tests der Starter geprüft, noch von keinem Menschen getestet.

## Blätter und Nadeln sind durchlässig

Ob eine Fläche eines Modells feststeht, sagt sein Material (`noCollDet`). Im Spiel selbst ist das Flag an allen Blättern
und Nadeln gesetzt, in ausgetauschten Modellen oft nicht: In L'Hiver war die häufigste Kiefer
(`NW_NATURE_TANNE_75P`) vom Knie aufwärts im Umkreis von gut vier Metern eine Wand. Bei Bäumen und Büschen (nach dem
Namen des Modells) gelten deshalb durchbrochene Texturen (mehr als ein Fünftel durchsichtig) als nicht fest, auch für
Sicht und Pfeile. Rinde, Stämme und Felsen haben deckende Texturen und bleiben fest. Gilt für alle Mods und für Modelle
aus „Grafik aus anderen Mods“; die Welten des Grundspiels ändern sich dadurch nicht.

KI-erstellt, mit einer Physikprobe ohne Fenster geprüft, noch nicht im Spiel und von keinem Menschen getestet.

## Mod-Unterstützung

- Skripte der Mods: viele Ikarus-/LeGo-Zugriffe nachgebaut (Schadensregeln, Charakterbildschirm, Namensfarben,
  Handelswert, Balken, Talentübersicht, Bücher blättern, Gegenstände in der Hand, fehlende Externs).
- Freies Zielen für Mods mit Gothic Free Aim: erste zwei Stufen; in diesen Mods ungetestet. Ohne GFA: siehe
  [comfort.md](comfort.md#freies-zielen-freeaimall-aus).
- Archolos 2.0 (eigenständige Ausgabe): lädt aus dem unveränderten Installationsordner. Benötigt die Korrektur im
  ZenKit-Submodul.
- Welten der Mods: viele bisher übergangene Angaben wirken jetzt (Geräusche, versteckte Objekte, Auslöser,
  Nebelzonen).
- Fehlliste: Was Mods anfordern und nicht bekommen, steht je Mod in `gaps.tsv`.
- Verwandlung in ein Tier: der Held behält dabei, was ihm schon erzählt wurde (`Npc_KnowsInfo`). Vorher galten in
  Tiergestalt alle Gespräche als nie geführt, und Fristen erledigter Aufgaben konnten auslösen. Nicht getestet.
- 🤖 Archolos 2.0 und Legend of Ahssûn: Lücken aus den Skripten geschlossen (Questzustände, Glücksspiele, Effekte
  und Bewusstlosigkeit, Gegenstandswerte, Untertitel der Videos, Ablegen von Dingen). Nicht im Spiel gesehen; Liste
  des Offenen: [mods/archolos2.md](mods/archolos2.md), [mods/ahssun.md](mods/ahssun.md).
- Funktionen, die nur in Windows-Plugins (DLL, Union) stecken, werden nicht geladen.

## Optionen im Spiel

Einstellungen → *Mod-Optionen* (bei New Adventure *OpenGothic*): Komfortfunktionen (Erfahrungsleiste, Rennen,
Schnellplündern auf `G`, Inventar-Reiter, Autosave, Kompass, Gegenstandsmarkierung auf `V` und andere), Bild, Licht,
Wasser, Himmel und Wetter, auf Seiten nach Themen. Die Komfortfunktionen sind eigene Nachbauten in der Engine, nicht die Union-Plugins.

Einzelheiten: [comfort.md](comfort.md). Eine Mod kann Schalter für ihre Laufzeit festlegen: [mod-force.md](mod-force.md)
(KI-erstellt, noch nicht von einem Menschen getestet).

## Grafik

Bloom, Tiefenschärfe, Nachschärfen, Oberflächenrelief, Wasser mit Kräuselwellen, Küstenwellen und Schaum,
wetterabhängiger Seegang, begrenzte Helligkeit nahe Lichtquellen.

Wetter: bedeckte Tage, Regen, Gewitter, Sturm und Nebel, zufällig je Tag oder im Menü gestartet. Die Wolken kommen
ohne Texturen aus, ihre Schatten ziehen über das Land, unter geschlossener Decke gibt es keinen Sonnenschatten. Ein
Gewitter baut erst Wolkentürme am Horizont auf und hat sichtbare Blitze, der Donner folgt nach der Entfernung. Im Sturm biegen sich Bäume und Gras in Böen, der Regen fällt schräg.
Der Schalter „3D-Wolken“ (aus) zeichnet die Wolken als Volumen statt als flache Decke.
Regen macht das Land nass, nach einigen Minuten stehen Pfützen; unter Dächern und in Höhlen bleibt es trocken.

Wetter und Wasser im Einzelnen: [weather-water.md](weather-water.md).

### Kerzen, Fackeln und Feuer

Die Welt gibt Kerzen und Lagerfeuern etwa gleich große Lichtreichweiten (3 bis 5 m). Mit dem quadratischen
Abstandsgesetz der Engine hing die Helligkeit nur an dieser Reichweite: Eine Kerze beleuchtete ein Zimmer wie ein
Lagerfeuer, beide in der Nähe heller als die Sonne, und das Lagerfeuer endete nach wenigen Metern. Jetzt bestimmt die
Art der Flamme die Helligkeit. Erkannt wird sie am Objekt, an dem das Licht hängt (Kerze, Öllampe, Fackel und
Laterne am Pfahl, Lagerfeuer und Herd), sonst am Namen der Lichtvorlage oder daran, dass ein warmes Licht flackert
(`common/world/voblight.cpp`, Stärken in `common/graphics/lightgroup.cpp`). Kerzen und Öllampen sind schwächer als
vorher, Lagerfeuer stärker und reichen weiter, Fackeln und Laternen etwa wie vorher.

- Flammen flackern leicht und bewegen sich um wenige Zentimeter. Das Licht eines Lagerfeuers sitzt 60 cm höher als in
  der Welt, über den Scheiten statt zwischen ihnen.
- Lichter, die das Original in die Wände eingerechnet hatte (statische Lichter ohne Flamme), leuchten mit halber
  Helligkeit. Hat eine Flamme zusätzlich ein eigenes bewegtes Licht, bleibt das eingerechnete aus.
- Mit Software-Strahlenschatten haben die Schatten von Punktlichtern weiche Ränder (`shader/rtsm/rtsm_omni_blur.comp`),
  und ein Teil jedes Lichts kommt ohne Schatten an, als Ersatz für das Streulicht vom Boden.
- Regler unter *Mod-Optionen → Licht, Feuer und Nacht → Feuer*: „Kerzen und Lampen“ (`flameLightSmall`, auch die eingerechneten Lichter), „Fackeln und
  Feuer“ (`flameLightLarge`), je 0 bis 300 %, und „Mindesthelligkeit“ (`minBrightness`, Standard 0): Licht, das jede
  Fläche mindestens bekommt (Seite *Licht und Dunkelheit*), damit Nächte und Keller spielbar bleiben. Alle drei wirken sofort.

Geprüft von der KI im Spielfenster (Velaya und Hauptspiel, 3440x1384, RTX 5070 Ti, Software-Strahlenschatten,
indirektes Licht Verfahren 4): Lagerfeuer nachts bei klarem Himmel und im Regen sowie mittags; Zimmer mit Kerzen nachts
und mittags; Marktplatz von Khorinis mit Laternen und ein Tor mit Wandfackeln nachts; die drei Regler über die
`Gothic.ini` (nicht über das Menü); ein Bild mit Ray-Query-Schatten (`-rtsm 0`).
Gemessen je Bild: am Lagerfeuer nachts 2,7 ms vorher, 3,5 ms jetzt (Punktlichter 0,4 auf 0,9 ms, dazu 0,2 ms für die
weichen Ränder); auf dem Marktplatz 2,5 auf 2,7 ms; in einem Zimmer mit vielen Lichtern unverändert.

Nicht geprüft: von Menschen; die Regler im Menü selbst; Fackel in der Hand; Zauberlichter (unverändert, sie kommen
aus Effekten statt aus der Welt); andere Schattenverfahren im Einzelnen (dort gelten die neuen Helligkeiten, die
Schatten bleiben hart); andere Mods; Android. Grenzen: Die Flamme selbst (Partikel) ist nicht größer geworden. Welche
Lichter Flammen sind, folgt aus Namen; ein Mod mit anderen Namen behält dort das alte Verhalten. Der Anteil ohne
Schatten scheint schwach durch dünne Wände.

### Dunkle Höhlen und Licht durch Wände

`[PATCHES] darkCaves` (*Mod-Optionen → Licht, Feuer und Nacht → Licht und Dunkelheit*, „Dunkle Höhlen“, 0 bis 100 %, Standard 0) nimmt unter der Erde das Licht
von allen Seiten weg. Es stammt vom Himmel: Das indirekte Licht weiß nichts vom Fels über einer Höhle. Lampen, Feuer
und Fackeln bleiben. Als Höhle gilt ein Ort, an dem der Himmel fast rundum verstellt ist; benannte Räume zählen nur,
wenn ihr Name nach Höhle, Mine oder Gruft klingt, Häuser bleiben also unverändert. Am Eingang läuft das Tageslicht über
einige Meter aus (`shader/lighting/cave_dark.glsl`, `Renderer::updateCaveDark`).

🤖 Mit `[PATCHES] skyLight=1` ([Himmelslicht nach Ort](sky-visibility.md), Standard aus, im Spiel nicht gesehen) tritt
an die Stelle dieser Regel der je Welt berechnete Anteil des Himmelslichts. „Dunkle Höhlen“ nimmt dann das Licht des
Sondengitters dort zurück, wo weniger als 2 % des Himmelslichts ankommen, für jede Fläche einzeln und unabhängig davon,
wo die Kamera steht. Ohne Sondengitter hat der Regler dann keine Aufgabe mehr.

Das Verfahren 4 wird nicht weiter gepflegt und ist nur noch über die `Gothic.ini` wählbar (siehe
[comfort.md](comfort.md)); dort lässt der Regler in der Molerat-Höhle unter der Brücke graue Flecken (von Conrad
am 26.12.2026 im Spiel gesehen). Beim indirekten Licht Verfahren 4 gilt der Regler auch für geschlossene Räume (Treppenhaus im Leuchtturm): Jede
Lichtsonde merkt sich, wie viel Himmel sie sieht; wo keine welchen sieht, gibt es kein Himmelslicht, zu Türen und
Fenstern hin weich (`shader/lighting/microrendering/`).

Ebenfalls ohne Schalter: Beim Verfahren 3 verschwindet das Licht einer weggesteckten Fackel nach etwa zwei Sekunden
(vorher eine halbe Minute). Kaminfeuer, die ein Mod-Skript in ein Haus stellt, gehen aus, wenn niemand da ist, und ihr
Licht hängt an der Flamme.

Außerdem, ohne Schalter: Eine Wand dicht an einer Lampe oder einem Feuer hält deren Licht auf, und ein erleuchtetes
Fenster wirft sein Licht höchstens 6,5 m weit (vorher bis über 14 m, als runder Fleck auf Nachbarhäusern).

Geprüft von der KI im Spielfenster (Velaya, 3440x1384, RTX 5070 Ti, indirektes Licht Verfahren 4): Waldhöhle am
Tag bei 0, 70 und 100 %, Sagittas Höhle mit brennenden Lampen, ein Höhleneingang, ein Turmzimmer und die Stadt am Tag
(unverändert); der Kamin im Turm und der Fleck an der Hauswand vorher und nachher.

Nicht geprüft: von Menschen; Minen und Grüfte; der Übergang in Bewegung; die Verfahren 1 bis 3 des indirekten Lichts;
der Regler im Menü selbst; andere Mods; Android. Grenzen: Beim Verfahren 3 wird mit dem Himmelslicht auch das von
Lampen zurückgeworfene Licht gedämpft. Spiegelndes Wasser in Höhlen bleibt unverändert.

## Bekannte Grenzen

- Spielstände des Originalspiels lassen sich nicht laden.
- New Adventure: Bei doppelter Spine-Installation ergänzt der Starter fehlende Archive aus der älteren Kopie
  (falsche Umlaute, fehlende Stimmen; im Spiel noch nicht bestätigt).
- Archolos 2.0: Mod-Skripte melden Fehler beim Lesen fremder Inventare.
- Android wurde mit diesen Änderungen nicht gebaut oder getestet.

## Durchsicht der Mods auf die Fehler aus Velaya 🤖

30.12.2026. Welten und Skripte aller installierten Spiele und Mods mit eigenen Werkzeugen (ZenKit) durchsucht, die
Engine gelesen. **Nichts davon von einem Menschen im Spiel geprüft.**

- **Leeres Ziel eines Auslösers.** Leere Einträge in Auslöserlisten oder leere Ziele haben auch Gothic II selbst
  (`DRAGONISLAND.ZEN`, `EVT_LEFT_ROOM_01_TRIGGERLIST_LIFT`), L'Hiver und LHE Pure (dazu `OC_EVT_GHOSTTRAP_LIST` in der
  alten Welt), New Adventure, Destiny und Odyssee (`ATHANOSWORLD`, `IRDORATH`, `ORCTEMPEL`, `SEAWORLD6`). Vor der Behebung
  ging das Ereignis dort an alle Objekte ohne Namen: Skriptauslöser, Schadenszonen, Effekte, in Gothic II, L'Hiver und
  Velaya auch an einen namenlosen Levelwechsel. Die Behebung in der Engine gilt für alle.
- **`INIT_<Welt>` nach dem Laden.** Läuft jetzt wie `INIT_GLOBAL` nach jedem Laden, für alle Spiele und Mods (bisher nur
  mit Ikarus). Ohne Ikarus sind Gothic II, Velaya, L'Hiver, LHE Pure, Renovation und Battle of the Kings 3. Beim
  Betreten einer schon besuchten Welt lief die Funktion schon immer. Geprüft: Ein Spielstand von Velaya lädt, die Funktion
  läuft, 75 s ohne Fehlermeldung.
- **Zeitpläne der Objekte** (`Wld_SetMobRoutine`, Laternen) wuchsen im Spielstand mit jedem Betreten einer Welt und mit
  jedem Laden. Ein Eintrag je Uhrzeit ersetzt jetzt den alten.
- **Befehle, die ewig warten.** Hat das Modell keine Animation zum Ziehen von Waffe, Bogen oder Zauber oder zum
  Wegstecken, wechselt die Figur ohne Animation (bisher nur das Wegstecken bei Monstern). `AI_Dodge` und `AI_PointAt`
  entfallen, wenn das Modell die Animation nicht hat. Ein Fall in einer Mod ist nicht belegt.
- **Offen.** `AI_PlayAni` wartet ohne Ikarus unbegrenzt auf eine vorhandene Animation, die nicht starten kann;
  `AI_UseMob` auf ein besetztes Objekt; `AI_UseItemToState` auf eine fehlende Animation. Zustandsschleifen laufen einmal
  je Sekunde, im Original vermutlich öfter. Gegenstände auf einem Schieber, der wegfährt, sind nicht untersucht (Schiffe
  und Boote in Archolos, Destiny und Odyssee).

## Things parked in the sky

Velaya keeps the ship of the dead and Thorben's two work tables high above the level until a mover brings them down.
The original does not see that far; with the longer draw distance they hang in the sky. Visuals of objects more than
10 m above the highest point of the landscape are therefore drawn far below the world. In the installed worlds this
hits Velaya and 20 palms over Odyssee's island Tamora. State: the sky of Velaya is clear (seen by the user in play); that ship and tables show up later is **not tested**.

## Load test of all worlds

23.12.2026, build 5f2a99c9, automatic: all 63 worlds of the installed games and mods load (`-w <world>`, a new game)
and run for 12 seconds without a crash. Looks, quests, level changes and savegames are not covered by it.

## Savegames and the binary copy of a level

A text level is copied to `cache/` in binary form on its first load. Writing that copy numbers the objects anew,
and savegames name objects by number: a save made in the first session no longer loaded in a later one
(`inconsistent *.sav vs world`, seen with Odyssee). The numbers of the source are now kept next to the copy
(`<copy>.ids`); saves written with the numbers of an older copy are recognised on load.
Tested by machine (six Odyssee saves, autosave and reload), not yet by a person.

Graphics from another mod, seen by the user in play (27.12.2026): Velaya with textures and models of L'Hiver loads and
looks changed. Not looked at in detail (collision of replaced meshes, other targets).

## Kein Geplauder

Schalter `muteSmalltalk` in beiden Startern (aus): legt den Spine-Patch 214 „Gothic II NPC Small Talk STFU“ darüber, der
die Tonaufnahmen des Geplauders durch Stille ersetzt. Nur wenn der Patch installiert ist. Noch nicht im Spiel gehört.
