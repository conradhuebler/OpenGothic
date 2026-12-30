# Was im Code und in den Daten nur für eine Mod oder ein Spiel gilt

Stand 30.12.2026, Zweig `mods`. 🤖 KI-geschrieben, durch Lesen des Codes, der Git-Geschichte und
der Seiten unter [mods/](mods/README.md) entstanden, nicht durch Spielen. Zeilennummern beziehen sich auf diesen
Stand.

Regel: Mod-eigenes Verhalten ist erlaubt. Es gehört nach Möglichkeit in eine Datendatei und steht in jedem Fall hier.

Die Seite führt auf, was an Namen oder Inhalten einer Mod oder eines Spiels hängt, und allgemeine Regeln, die erst
wegen **einer** Mod entstanden sind. Allgemeine Komfortfunktionen ([comfort.md](comfort.md)) stehen nicht hier. Die
Liste kann lückenhaft sein: Gesucht wurde nach Mod-, Welt- und Symbolnamen, nach der Abfrage `hasDma()` und in den
Mod-Seiten. Eine Regel, deren Anlass nirgends im Code genannt ist, kann so fehlen.

**Herkunft** (nach `git blame`):

- **Try**: schon im Original-OpenGothic ([Try/OpenGothic](https://github.com/Try/OpenGothic), `origin/master`).
- **Grundlage**: aus [Solessfir/OpenGothic](https://github.com/Solessfir/OpenGothic), auf dem unser Zweig aufbaut
  (Autoren Solessfir, borsuczyna und andere).
- **Zweig**: von uns im Zweig `mods` ergänzt.

**Im Spiel** bedeutet „von einem Menschen gesehen“. „Nein“ heißt: nur gebaut oder von der KI in Testläufen geprüft.

**Schalter** stehen in der `Gothic.ini`. „—“ heißt: nicht abschaltbar. Zeilennummern sind relativ zum genannten Stand
und verschieben sich mit späteren Änderungen.

## 1. Datendateien mit Einträgen für bestimmte Spiele und Mods

Alle sind beim Bauen fest in das Programm eingebaut (`CMakeLists.txt`). Herkunft: Zweig.

| Datei | Für | Inhalt | Ersetzen ohne Neubau | Im Spiel | Andere Spiele |
|---|---|---|---|---|---|
| `scripts/farlands/gothic2.farlands` | Gothic II | wo die Nachbarländer in der Ferne liegen, samt Berggipfeln | `[PATCHES] distantLands=0` schaltet ab; Format und eigene Einträge: [distant-lands.md](distant-lands.md) | nein | gilt für Level `NEWWORLD`, `OLDWORLD`, `ADDONWORLD` |
| `scripts/farlands/lhiver.farlands` | L'Hiver | dasselbe; erkannt an Gelände, das nur diese Mod hat (`ground`) | ebenso | nein | ohne dieses Gelände wirkungslos |
| `scripts/farlands/odyssee.farlands` | Odyssee | dasselbe für die `MOD…`-Level | ebenso | nein | nur diese Levelnamen |
| `scripts/homes/velaya.homes` | Velaya | Haus mit Turm gehört dem Helden ab `MIS_VELAYA_HOUSE` = 2, dann brennt dort nachts Licht | `[HOME]` in `Gothic.ini` oder `[OPENGOTHIC_HOME]` in der ini der Mod; `[PATCHES] homeLights=0` | nein | nur im Level `VELAYA` |

`velaya.homes` hat den früher fest in `common/world/fires.cpp` eingetragenen Fall ersetzt (Commit `0a5a6c2d`); gelesen
wird es in `common/world/fires.cpp:47` und in `Fires::resolveHomes`.

## 2. Code, der Namen einer Mod, Welt oder eines Skripts abfragt

### 2a. Die Schicht für Ikarus und LeGo (`common/game/compatibility/`)

Ikarus und LeGo sind Skriptbibliotheken, mit denen Mods den Speicher der Original-Engine lesen und beschreiben. Die
Schicht bildet diesen Speicher und die angesprungenen Stellen („Haken“) nach.

- **Wann aktiv:** nur wenn die Skripte sechs Ikarus-Symbole enthalten (`directmemory.cpp:294`, eingeschaltet in
  `gamescript.cpp:945`). Andere Spiele berührt sie nicht.
- **Herkunft:** der Kern (`directmemory`, `mem32`, `cpu32`, `phoenix`) stammt von Try; die Grundlage und unser Zweig
  haben ihn stark erweitert (Dateien `directmemory_*`, `hookaddresses.h`, `instancehandles`, `gapreport`).
- **Auf welche Mod zugeschnitten:** überwiegend auf **Archolos** (im Code „CoM“), auch Funktionen von Archolos 2.0.
  Beispiele: Herstellen und Rezepte, Köcher, Hauswände (`directmemory_engine.cpp:182`), Glücksspiele, Bestiarium,
  `STARTRAINNOW`, Speichersperre (`[PATCHES] saveLock=0` schaltet nur diese ab). Legend of Ahssûn profitiert bei
  Questzuständen und Haken (abgelegte Gegenstände, `directmemory_events.cpp:718`), Odyssee bei Angelzeug und Kellen
  in der Hand (`directmemory.cpp:2577`) und beim Drehen zum Wegpunkt (`directmemory_engine.cpp:201`). Die Aufzählung
  nennt Beispiele, nicht jeden Haken.
- **Freies Zielen** (`directmemory_freeaim.cpp`): für Mods mit dem Skriptpaket Gothic Free Aim.
- **Im Spiel:** weitgehend nein, siehe [archolos2.md](mods/archolos2.md) und [ahssun.md](mods/ahssun.md).

Außerhalb der Schicht gibt es Regeln, die nur bei Ikarus-Mods gelten (Abfrage `hasDma()`):

| Regel | Stelle | Herkunft |
|---|---|---|
| Ein **nicht** schwimmender NPC nahe beim Helden, der 12 s feststeckt, wird zum Wegpunkt getragen (für den Helden gilt das immer, siehe Abschnitt 3) | `common/world/objects/npc.cpp:2383` | Grundlage, vom Zweig geändert |
| Befehle nach einem Zustandsstart bleiben in der Warteschlange (Dreiergespräche) | `npc.cpp:3735` | Grundlage |
| Neuer Tagesablauf beendet den alten Zustand sofort (Szenen in CoM) | `npc.cpp:6146` | Grundlage |
| Im Dialog wird auch auf die Befehle des Gegenübers gewartet | `common/ui/dialogmenu.cpp:98` | Grundlage |
| Benutzt ein NPC einen Gegenstand und wird weggeschickt, endet die Benutzung | `npc.cpp:2443` | Grundlage |
| `AI_GotoWP` ohne Weg im Wegnetz geht geradeaus | `npc.cpp:3701` | Grundlage |
| Eine Animation, die 8 s nicht starten kann, wird übersprungen | `npc.cpp:3805` | Grundlage |
| Der Todesstoß läuft über die Lebenspunkt-Haken (CoM hält wichtige Figuren am Leben) | `npc.cpp:5481` | Grundlage |
| Während Szenen und Endtafeln tut der Spieler nichts | `common/world/world.cpp:931` | Grundlage |
| Nach dem Laden starten Ikarus und LeGo neu | `common/game/gamesession.cpp:203` | Grundlage |
| Tasten, Statusseite, Anzeigen und gesperrte Kamerafahrten der Mod | `common/mainwindow.cpp:289,1892,2240` | Grundlage und Zweig |

### 2b. Einzelne Namen im übrigen Code

| Was | Warum (Mod) | Stelle | Herkunft | Schalter | Im Spiel | Andere Spiele |
|---|---|---|---|---|---|---|
| `VLK_574_MUD` darf trotz „Freunde schonen“ getroffen werden | Vorbild Union-Plugin zNoFriendlyFire | `common/game/gamescript.cpp:2656` | Zweig | `noFriendlyFire` (aus) | nein | nur wenn es die Figur gibt (Gothic II) |
| In `USEITPO_CONST_MANA` zählt der freie Himmel als Raum ohne Besitzer | Velaya | `gamescript.cpp:2203` | Zweig | — | unklar: [velaya.md](mods/velaya.md) sagt nicht getestet | jede Mod mit einer Funktion dieses Namens |
| Brahim auf seinem Berg trägt keine Fackel (Liste `noTorch`, Mod erkannt an `VEL_BENGAR_GHOST_01`) | Velaya | `common/world/worldobjects.cpp:549` | Zweig | alle NPC-Fackeln: `npcTorches=0` | nein | keine |
| Hafenboote `NW_HARBOUR_BOAT_…` schaukeln langsam, jetzt in jeder Welt | Velaya (vorher nur `newworld.zen`) | `common/world/triggers/movetrigger.cpp:121` | Try, erweitert vom Zweig | — | **ja** (25.12.) | jede Welt mit diesen Objektnamen |
| Trank-Instanzen `ITFO_POTION_HEALTH_/MANA_` für die Trank-Tasten (Gothic II hat dafür eigene Skriptfunktionen) | **Gothic I** | `gamescript.cpp:2501` | Grundlage | `[GAME] usePotionKeys` | nein | Gothic-I-Mods mit anderen Namen haben keine Trank-Tasten |
| Inventar-Kategorien der Mod (`CATINV_…`, `INV_CAT_GROUPS`) | Archolos | `gamescript.cpp:361-389` | Grundlage | — | nein | nur mit diesen Symbolen |
| Getippte Antworten (`?Name`) | Archolos | `gamescript.cpp:1837` | Grundlage | — | nein | nur Antworten mit `?` |
| `OG_…`-Skriptfunktionen, `OG_LOADSCREEN`, ini-Abschnitte `[OPENGOTHIC_…]` | unsere eigenen Mods ([mod-api.md](mod-api.md), [mod-force.md](mod-force.md)) | `common/game/modapi.cpp` (Skriptfunktionen), `common/gothic.cpp:702`, `common/utils/modforce.cpp` | Zweig | — | nein | nur Mods, die sie benutzen |
| Start von Archolos als eigenes Spiel: Startwelt `ARCHOLOS_MAINLAND.ZEN`, Erkennung ohne `GOTHIC.DAT` | Archolos 2.0 | `common/gothic.cpp:745`, `common/commandline.cpp:369,480` | Zweig | `-w` für die Welt | nein | nur wenn `newworld.zen` fehlt |
| Android wählt `TheChroniclesOfMyrtana.ini` selbst; eigene Archolos-Ausgabe | Archolos | `common/commandline.cpp:359`, `android/CMakeLists.txt:20` | Grundlage | `-game:` | nein | nur Android |
| Wüstenwelt am Namen (`DESERT`, `VARANT`, `WUESTE`): immer Sonne | Odyssee | `common/game/weather.cpp:401` | Zweig | `[PATCHES] dryWorlds` ergänzt nur | nein | jede Welt mit solchem Namen |
| Hitzeflimmern am Boden bei `DESERT`/`VARANT` | Odyssee | `common/graphics/heathaze.cpp:43` | Zweig | `[HEAT] <Welt>=0`, `[OPENGOTHIC_HEAT]`, `heatHaze` | nein | ebenso |
| Staubiger Dunst, kein offenes Meer bei `DESERT` | Odyssee | `common/graphics/backdrop.cpp:109` | Zweig | `[HAZE] <Welt>=0`, `[OPENGOTHIC_HAZE]` (nur Dunst) | nein | ebenso |
| Ansage beim Hinüberlaufen („nach Khorinis“, „ins Minental“, „nach Jharkendar“) | Gothic II | `common/game/crossing.cpp:30-37` | Zweig | `walkAcross` (aus) | nein | sonst „ins Nachbarland“ |
| CoM-Musik: eigene Musikdaten und Aufnahmen (OGG) | Archolos | `common/game/definitions/musicdefinitions.cpp:63`, `common/gamemusic.cpp` | Grundlage | — | nein | nur mit diesen Daten |
| Untertitel der Videos aus `<Video>.SRT` | Archolos 2.0 | `common/ui/videowidget.cpp:332` | Zweig | — | nein | nur Videos mit solcher Datei |
| Spielausgaben erkannt an `TheChroniclesOfMyrtana.ini` im Android-Starter und seinen Werkzeugen | Archolos | `android/launcher/java/org/opengothic/app/GameFiles.java:280`, `android/tools/game_package.py:78` | Grundlage und Zweig | — | nein | nur Android |

### 2c. Namen aus dem Grundspiel (Gothic I und II)

Diese Regeln kennen Texturen, Objekte oder Figuren der Originalspiele. Mods, die dieselben Namen benutzen, bekommen sie
mit; Mods mit eigenen Grafiken nicht.

| Was | Stelle | Herkunft | Schalter |
|---|---|---|---|
| Welche Texturen Fenster oder Läden sind, mit Lage der Scheibe | `common/graphics/windowdata.cpp:34` ff. | Zweig | `realWindows`, `stainedGlass` |
| Zwei Laternentexturen mit leuchtendem Glas | `common/graphics/material.cpp:33` | Zweig | `lanternGlow=0` |
| Ausblenden von Pflanzen vor der Kamera (`NW_NATURE_…`) | `common/graphics/cameraobstruction.h:14` | Grundlage | `[ENGINE] cameraObstructionFade=0` |
| Schiffsbausätze `OG_SHIP_…` aus Texturen des Spiels | `common/graphics/mesh/shipkit.cpp:230` | Zweig | nur auf Wunsch einer Mod |
| Wiesen (keine bei `WASTELAND`, `VOLCANO`, `DESERT`), Kartensymbole, Flammen, Rauch und Glutpfeile nach Namensteilen | `meadowmap.cpp:31`, `worldmap.cpp:47`, `pfx/pfxbucket.cpp:476`, `itemglow.cpp:16` | Zweig | je eigene Option |
| Leichen mit alter Münze (`ITMI_OLDCOIN`) bleiben liegen | `common/world/objects/npc.cpp:684` | Grundlage | — |
| Lichtvorlagen nach Namen (`NW_STANDART_DARKBLUE` u. a.) | `common/world/voblight.cpp:61` | Try | — |
| Wasserfall-Material, Startpunkt `START_GOTHIC2`, „Khorinis port hack“ | `material.cpp:41`, `waymatrix.cpp:446`, `movealgo.cpp:618`, `physics/dynamicworld.cpp:124` | Try | — |
| Bekannte Fehlauslöser auf der Dracheninsel werden nicht gemeldet | `common/world/world.cpp:902` | Try | — |
| Tippfehler in L'Hiver bei `AI_UseMob` führt nicht zum Hängen | `npc.cpp:3963` | Try | — |
| gelockerte Bedingung beim Schieber-Tempo (Boot bei Lares in L'Hiver sprang) | `movetrigger.cpp:51` | Try | — |

Die erzeugte Karte (`generatedMap`) kennt die Kartenobjekte der Originalspiele mit festen Namen (`MAP_WORLD`, `MAP_NEWWORLD`,
`MAP_OLDWORLD`, `MAP_ADDONWORLD` und Varianten, `common/ui/generatedmap.cpp:54`).

## 3. Allgemeine Regeln, die wegen einer Mod entstanden sind

Diese Regeln gelten für **alle** Spiele und Mods. **Herkunft:** alle stammen aus dem Zweig (nach `git blame`
geprüft); Ausnahmen stehen bei der Stelle. Einzelheiten:
[mods/velaya.md](mods/velaya.md) und [mods.md](mods.md#durchsicht-der-mods-auf-die-fehler-aus-velaya-). Pfade ohne
Verzeichnis liegen in `common/`.

### Skripte und Laden

| Regel | Anlass | Stelle | Schalter | Im Spiel | Wirkung anderswo |
|---|---|---|---|---|---|
| `Init_Global` und `Init_<Welt>` laufen nach jedem Laden | Velaya: Titel fiel auf „Gildenlos“ zurück | `game/gamesession.cpp:210` | `initOnLoad` (an) | nein | wie im Original; Funktionen, die nun zusätzlich laufen, sind nur für Velaya im Testlauf geprüft; `0` = nur bei Ikarus-Mods wie vor dieser Änderung |
| Skripte dürfen Konstanten beschreiben | Velaya (`TXT_GUILDS`) | `game/gamescript.cpp:2722` | — | nein | wie im Original |
| Ein Auslöser mit leerem Ziel trifft niemanden | Velaya: nach dem Schlafen auf der Dracheninsel | `world/world.cpp:895` | `emptyTriggerIgnored` (an) | **ja** (30.12.) | auch Gothic II, L'Hiver, New Adventure, Destiny, Odyssee haben leere Ziele; `0` = trifft alle unbenannten Objekte wie vorher |
| Angriff aus einem Tagesablauf nimmt das gesetzte Ziel | Velaya: Geisterschlacht | `game/gamescript.cpp:4324` | — | **ja** (26.12.) | jeder Angriff ohne `other` |
| Monster mit `AIV_FightDistCancel` = 0 bekommen beim Angriff den Skriptwert `FIGHT_DIST_CANCEL` | Velaya: Kapitän des Totenschiffs | `game/gamescript.cpp:4334` | — | nein | geht über die Skriptdaten hinaus; Original nicht geprüft |
| Monster stecken Waffen ohne Animation weg; fehlt eine Animation zum Ziehen oder Wegstecken, wird ohne sie gewechselt | Velaya (Zombie), Durchsicht | `world/objects/npc.cpp:5271` | — | nein | verhindert ewig wartende Befehle |
| Eine nicht vorhandene Dialogzeile spricht nicht die nächste im Alphabet | Velaya (`NODIALOG`) | `game/asyncspeech.cpp:90` (Zeile aus Try) | — | nein | stumm statt falsch |
| Namen von Modellen mit Leerzeichen dahinter oder doppelter Endung (`X.ASC.ASC`) werden gefunden | Legend of Ahssûn | `resources.cpp:1003`, `1010` | — | nein | nur solche Namen |
| Eine Lieferung, die keine Quest nennt, zählt unter Bedingungen trotzdem zu einer | Velaya (Thorbens Werkzeuge) | `game/questneeds.h:21` | `[PATCHES] questNeeds` (aus) | nein | jedes Spiel, wenn eingeschaltet |
| Ein verwandelter Held behält, was ihm gesagt wurde | Velaya (Goblin-Quest) | `game/gamescript.cpp` (`infoOwner`) | — | nein | alle Verwandlungen |

### NPCs und Bewegung

| Regel | Anlass | Stelle | Schalter | Im Spiel | Wirkung anderswo |
|---|---|---|---|---|---|
| Zustandsschleife mindestens einmal je Sekunde | Velaya: Pestwachen warnten nicht | `world/objects/npc.cpp:4390` | `stateLoopSecond` (an) | nein | alle Zustände laufen häufiger als vorher (Vorgabe war 5 s); `0` = einmal je Wahrnehmungszeit (Vorgabe 5 s) |
| Von `B_RemoveNpc` Entfernte lassen nichts fallen | Velaya: Armbrüste blieben liegen | `npc.cpp:916` | — | nein | gilt für jeden, der getötet wird, während ein Teleport zum Totenpunkt ansteht |
| Ab 50 m Abstand gibt eine fremde Figur die Verfolgung zum Helden auf | Velaya („Irrer“) | `npc.cpp:723` | — | nein | Gruppenmitglieder ausgenommen |
| Weit entfernte Tagesablauf-Wege enden am Ziel, ohne gelaufen zu werden | Velaya (Brahim) | `world/objects/npcunseen.cpp:60` | — | nein | alle fernen NPCs |
| Wer aus der Welt fällt, kommt an seinen Wegpunkt zurück | Velaya | `npc.cpp:702` | — | nein | heilt auch alte Spielstände |
| Weg zu einer Person über das Wegnetz, wenn geradeaus nicht geht | Velaya (Boltan, Canthar) | `npc.cpp:2278` | — | nein | alle |
| Nur noch klettern, wenn der Wegpunkt über 1 m höher liegt; wer 20 s nicht näher kommt, wird versetzt | Velaya (Taverne) | `game/movealgo.cpp:1814`, `npc.cpp:2430` | `climbOnlyUp`, `carryStuckNpc` (beide an) | nein | auch ferne NPCs (ungesehen schon nach 6 s); `0` je = altes Verhalten |
| Wegpunkte gehen bei Namensteilen vor Ablagepunkten | Velaya (`TAVERNE`) | `world/waymatrix.cpp:502` | — | nein | jedes `AI_Teleport` mit ungenauem Namen |
| Schwimmer haben einen Wegpunkt an der Oberfläche erreicht | Velaya (Bad) | `game/movealgo.cpp:1260` | — | **ja** (Szene läuft durch) | alle Schwimmer |
| Ein Gespräch gilt erst als beendet (`InfoManager_HasFinished`), wenn der Held dort ist, wohin es ihn geschickt hat | Velaya (Wachen an der Minecrawlerhöhle schossen sofort) | `game/gamescript.cpp`, `infomanager_hasfinished` | — | **ja** (31.12.) | jedes Skript, das nach einem Gespräch darauf wartet; wie das Original es regelt, ist nicht geprüft |
| Neuer Tagesablauf setzt `self.wp` sofort | Velaya (blutiger Tobi) | `npc.cpp:6142` | — | nein | alle |
| Fern vom Helden wird eine Figur an ihren Tagesablauf-Punkt gesetzt, auch an einen ohne Weg dorthin | Archolos (Dorfbewohner auf `TOT2`) | `npc.cpp:3694` | — | nein | alle fernen Figuren |
| Nur wirklich gewirkte Zaubereffekte gelten als aktiv | Archolos (Lichtzauber in Quest Q501) | `graphics/mdlvisual.cpp:534` | — | nein | jede Skriptabfrage nach aktiven Zaubern |
| Geister werden vom Rundschlag nur getroffen, wenn sie den Helden angreifen | Velaya | `npc.cpp:3004` | `splash` (Vorgabe aus) schaltet den Rundschlag erst ein | nein | jede Figur mit Geister-Kennzeichen |
| Rückverwandlung gibt die eigene Tierkennung zurück | Velaya: Widerstandstrank | `npc.cpp:191`, `npc.cpp:584` | — | nein | alle Verwandlungen |
| Sitzen und Knien bleiben während einer Kamerafahrt | Velaya (Erhebung in den Adel) | `game/playercontrol.cpp:1597` | — | nein | alle gesperrten Szenen |
| Ein Held, den ein Skript zu einem Wegpunkt schickt und der 12 s nicht vom Fleck kommt, wird hingetragen | Velaya (Bad) | `npc.cpp:2383` | — | nein | jedes Spiel, auch schwimmend |
| `AI_ContinueRoutine` behält die danach eingereihten Befehle | Velaya (Canthar), Odyssee | `npc.cpp` (`AI_ContinueRoutine`) | — | nein | alle |
| `Wld_SetTime` behält die Befehle des Helden | Archolos, Velaya | `npc.cpp:802` | — | nein | jeder Zeitsprung; Original nur vermutet |
| Ein vom Skript gestarteter Zustand gewinnt gegen den Zustand am Gesprächsende | Velaya (Zeremonie) | `npc.cpp:3749` | — | nein | jedes solche Gespräch |
| Wege unter Gebäuden, die ein Mover erst herbringt, gelten als erreicht | Battle of the Kings | `game/movealgo.cpp:1253` | — | nein | jede Welt |
| Klettern von einem Schritt zurück unter Überhängen und an zurückweichenden Wänden | Velaya (Kloster, Fels am Schiff) | `npc.cpp:6238`, `6292` | — | nein | nur der Held, jede Welt |

### Gespräche

| Regel | Anlass | Stelle | Schalter | Im Spiel | Wirkung anderswo |
|---|---|---|---|---|---|
| Greift das Gegenüber im Gespräch an, warten Auswahl und Ende auf den Kampf | Velaya (Dar) | `ui/dialogmenu.cpp:606`, `game/gamescript.cpp:3841` | — | **ja** | laut Kommentar beenden Gothic-II-Skripte Gespräche vor Angriffen |
| Was dem Helden aufgetragen ist, wird abgewartet | Velaya (Degenübung) | `ui/dialogmenu.cpp:98` | — | **ja** (Szene läuft durch) | alle Spiele |
| Eine Wache spricht aus, bevor der Held zurückgeschickt wird; wer gerade fortschickt, spricht ihn nicht erneut an | Velaya (Stadttor) | `game/gamescript.cpp:4464` | — | nein | alle Wachen |
| Kein zweiter Name über einer Zeile, die ihn schon enthält | Velaya (Goblin-Bosse) | `ui/dialogmenu.cpp:82` | — | nein | nur solche Zeilen |
| Untertitel für Zeilen ohne Dialogfenster | Velaya (Gespräche zu dritt) | `npc.cpp:633` | `[GAME] subTitles` | nein | jede solche Zeile von oder an den Helden |

### Welt und Darstellung

| Regel | Anlass | Stelle | Schalter | Im Spiel | Wirkung anderswo |
|---|---|---|---|---|---|
| Was mehr als 10 m über dem höchsten Geländepunkt liegt, wird nicht gezeichnet | Velaya: Schiff und Tische am Himmel | `world/objects/vob.cpp:161` | — | **ja** (Himmel frei) | trifft auch 20 Palmen in Odyssee |
| Das Gleiche für Tote | Velaya: Leichen des Totenschiffs | `npc.cpp:7045` | — | nein | alle Toten so weit oben; Beute dort ist verloren |
| Rüstung mit Missionsflag ist nicht plünderbar | Velaya (`ITAR_MISSIONFLAG`) | `world/objects/item.cpp:320` | — | nein | jede solche Rüstung in jedem Spiel |
| Bildschirmeffekte ohne Ende bleiben; Sichtfeld aus `morph.fov` | Velaya (Trank) | `graphics/mdlvisual.cpp:469` | — | **ja** (27.12., „Trank hat geklappt“) | alle Effekte dieser Art |
| Kamerafahrt ohne Ziel um den Helden schaut auf ihn | Velaya | `world/triggers/cscamera.cpp:286` | — | **ja** (Szene läuft durch) | nur solche Fahrten |
| Geräuschzeiten über Mitternacht | Velaya (Taverne) | `world/worldsound.cpp:65` | — | nein | wie angegeben |
| Von zwei gleichnamigen Tondateien zählt die neuere | Velaya (Stimme der Heldin) | `resources.cpp:132` | — | nein | alle WAV-Dateien |
| Versteckte Körper kollidieren, wenn die Welt es sagt | Odyssee (Schiffsplanken) | `graphics/objvisual.cpp:212` | — | nein | alle solchen Objekte |
| Levelwechsel warten ihre Verzögerung ab (`fire_delay`) | Odyssee (Schiffe) | `world/triggers/zonetrigger.cpp:14`, `abstracttrigger.cpp:97` | — | nein | alle |
| Levelwechsel nur, wo der Spieler ihn auslösen darf | Velaya (gesperrter Übergang) | `world/triggers/zonetrigger.cpp` | — | nein | alle |
| Verzögerter Auslöser ohne Ziel feuert trotzdem | The Golden Gate, New Adventure | `world/triggers/abstracttrigger.cpp:240` | — | nein | alle |
| Kein offenes Meer in Schiffs- und Bootsrümpfen, auch in später ankommenden | Velaya (Totenschiff) | `graphics/hullmap.cpp`, `hulltracker.cpp`, `shader/water/hull.glsl` | — | nein | jede Welt mit Schiffen |
| Auf GPUs ohne BC-Texturformate laden große Texturen halb so groß | Archolos auf Telefonen mit 8 GB | `resources.cpp:989` | — | nein | jedes Spiel auf solchen GPUs |
| Unsichtbare Mover bleiben unsichtbar; Mover aus Partikeln werden gezeichnet | Velaya (Schild, Teleportlicht) | `world/triggers/movetrigger.cpp:26`, `159` | — | nein | alle |
| Geräusche wandern mit dem Objekt, an dem sie hängen | Velaya (Fliegen) | `world/objects/vob.cpp:32` | — | nein | alle |
| Blattwerk ohne `noCollDet` ist keine Wand | L'Hiver (Tannen) | `graphics/mesh/foliage.cpp` | — | nein | alle Pflanzen mit ausgestanzten Texturen |
| Kein Relief aus stark gedehnten Texturen (ab 6 cm je Texel schwächer) | Archolos (Berge) | `shader/materials/main.frag:355` | wirkt nur mit `[ENGINE] bumpMapping` (aus) | nein | jede Welt |
| Schräges Wasser mit Wellen ist ein Meer; eine Wüste mit See bekommt kein offenes Meer | Odyssee | `graphics/coastmap.cpp:192`, `332` | — | nein | gemessen: andere installierte Welten weit unter der Schwelle |
| Fackeln mit Flamme, aber ohne Licht, leuchten | Legend of Ahssûn | `world/objects/staticobj.cpp:89` | — | nein | jede solche Fackel |
| Straßenlampen gehen abends an, auch ohne Skript-Tagesablauf | Legend of Ahssûn | `world/worldobjects.cpp:1374` | `[PATCHES] lampsAtNight` (an) | nein | jede Welt |
| Seitenzahlen in Büchern mit eigenen Rändern | Odyssee | `gothic.cpp:2042` | — | nein | nur solche Bücher |
| Zweite, leicht höhere Wasserfläche zählt als Meer | Odyssee | `graphics/coastmap.cpp:261` | — | nein | jede Welt |
| Zwei Nebelzonen, umgestülpte Kästen | Archolos, Odyssee | `world/zonefog.cpp:32` | — | nein | nur solche Zonen |
| Auslöser und Schadenszonen mit Modell werden gezeichnet | Archolos (Stacheln, Gruben) | `world/triggers/abstracttrigger.cpp:60` | — | nein | wie in den Weltdaten |
| Gleichnamige Archive aus mehreren Mod-Ordnern, Groß- und Kleinschreibung egal | Spine-Installationen, `ODYSSEE.MOD` | `gothic.cpp:106` | — | nein | nur Dateisuche |

### Werte, die an einer Mod abgestimmt wurden

| Regel | Abgestimmt an | Stelle | Schalter | Im Spiel | Wirkung anderswo |
|---|---|---|---|---|---|
| Leuchtfeuer: Lagerfeuer auf einem Turm brennt nur mit Wärter und ist fern als Punkt sichtbar | Velaya (Jacks Leuchtturm) | `world/fires.cpp:27-33` | keiner für die Regel; `fireRadius=0` lässt alle Feuer brennen | nein (KI-Bilder) | trifft laut Zählung auch Khorinis und L'Hiver |
| Schwelle für „geschlossener Raum“ beim dunklen Höhlenlicht | Höhleneingänge in Velaya | `shader/lighting/cave_dark.glsl:29` | `darkCaves` | teilweise (Molerat-Höhle, 26.12.) | alle Höhlen |
| Ersatzlandschaften halten Abstand zu begehbaren Wegen | L'Hiver (Länder ineinander geschoben) | `graphics/backdropmesh.h:65` | `distantLands=0` | nein | nur wo eine `.farlands`-Datei es verlangt |
| Fern-Ansicht: eine Mod-Welt, die auf einer Welt des Grundspiels aufbaut, wird an gleichen Eckpunkten erkannt | Velaya auf Khorinis | `graphics/backdropmesh.h:129` | `distantLands=0` | nein | keine Namensabfrage, reine Geometrie |

## 4. Eigene Mods und Werkzeuge

Die eigenen Mods liegen außerhalb dieses Repositorys (`<Arbeitsordner>/mods/<Name>/`) und sind hier nicht erfasst. Zum
Repository gehören nur die Werkzeuge: Modstarter (`tools/modstarter`, `scripts/modstarter.py`; beide erkennen die
Archolos-Ausgaben an `KM_Worlds.mod` und `TheChroniclesOfMyrtana.ini`), `scripts/gfxpack.py`, `scripts/welteditor.py`,
`scripts/datpatch.py`, `scripts/mod_api.d` und der Level-Editor `spacer/`.

Auch zwei mitgelieferte Bibliotheken sind wegen Mods durch eigene Abzweige ersetzt: ZenKit (Ladefehler in Archolos 2.0
und in Renovation) und dmusic (Absturz in zwei Welten von Odyssee).

## 5. Fest im C++-Code, was in Datendateien gehören könnte

Vorbild ist `scripts/homes`: eine eingebaute Textdatei, ersetzbar über `Gothic.ini` oder die ini der Mod.

| Was | Heute | Empfehlung |
|---|---|---|
| Wüstenwelten | drei getrennte Namenslisten (`weather.cpp` mit `WUESTE`, `heathaze.cpp` ohne, `backdrop.cpp` nur `DESERT`) | **zuerst:** eine Datei je Welt (Wetter, Hitze, Dunst); behebt auch die Uneinheitlichkeit |
| Einzelausnahmen je Mod: `noTorch`, `USEITPO_CONST_MANA`, `VLK_574_MUD` | im Code | **bald:** eine gemeinsame Datei je Mod (etwa `scripts/quirks/<mod>.quirks`); klein, und jede neue Ausnahme kommt ohne C++ aus |
| Fenster- und Laternentexturen | Tabellen im Code | später, sobald eine Mod eigene Fenster braucht |
| Ansagen beim Hinüberlaufen | im Code | in die `farlands`-Dateien, dort steht das Nachbarland schon |
| Hafenboote, Dracheninsel-Auslöser | im Code (Try) | lassen, damit der Abstand zum Original klein bleibt |
| Ikarus-/LeGo-Haken | im Code | lassen: das ist Programmverhalten, keine Daten |

Die Regeln aus Abschnitt 3 sind Verhalten der Engine und lassen sich nicht als Daten ausdrücken. Wo eine davon stört,
wäre ein Schalter der Weg; die meisten haben heute keinen.
