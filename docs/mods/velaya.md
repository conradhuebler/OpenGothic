# Velaya – Geschichte einer Kriegerin (Spine 26, Version 1.1)

Stand 24.12.2026. „Gesehen“ heißt: im Spiel von einem Menschen bestätigt. Alles andere ist gebaut, aber nicht bestätigt.

## Behoben

- **Totenschiff und Thorbens Tische hingen am Himmel.** Die Welt parkt sie hoch über dem Level, bis ein Schieber
  (bewegliches Objekt, `zCMover`) sie herunterholt; mit der größeren Sichtweite wurden sie sichtbar. Was mehr als 10 m
  über dem höchsten Punkt der Landschaft liegt, wird nicht mehr gezeichnet. **Gesehen:** Der Himmel ist frei. Offen: ob
  Schiff und Tische später richtig erscheinen.
- Schwarzes Bild nach dem Intro (Kamerafahrt ohne Blickziel).
- Dar schlägt jetzt im Gespräch zu, bevor Thekla kommt. **Gesehen.**
- Der falsche Satz über den Kommandanten am Ende von Gesprächen ist weg.
- Der blutige Tobi führt wieder durch den Wald.
- Zweites Schild am See (unsichtbarer Schieber mit demselben Modell).
- Titel nach dem Bürger- oder Baronin-Werden, Zeremonie am Ende, Teleporter, Schriftrollen zum Einrichten des Hauses,
  Geräusche der Taverne über Mitternacht.

- Übung am Wasserfall: Die Antwort „Bad“ erscheint erst, wenn die Übung gezeigt ist; die Kamerafahrt ohne
  Zielpunkt schaut auf Velaya, solange sie darin kreist; schwimmend gilt ein Wegpunkt an der Oberfläche als
  erreicht. **Gesehen:** Die Szene läuft durch.

- 🤖 **Orlan und Rukhar auf der Kommode in der Taverne**, Rukhar nicht ansprechbar. Beide kamen aus ihren Zimmern im
  Obergeschoss nicht mehr heraus: Vor der geschlossenen Tür oder hinter dem selbst geöffneten Türblatt kletterten sie auf
  Möbel daneben, am Ende auf einen Schrank, und kamen nicht herunter. Rukhars Gehbefehl endete nie, alles danach aus dem Gespräch nach der
  Übung blieb in der Warteschlange. Drei Änderungen an der Engine, sie gelten für alle Spiele und Mods:
  - NPCs klettern auf dem Weg zu einem Wegpunkt nur noch, wenn dieser mehr als 1 m über ihnen liegt.
  - Wer seinem Wegpunkt 20 Sekunden lang nicht näher kommt, wird dorthin versetzt (auch in Sichtweite; Zeile im
    `log.txt`: „gets no nearer to the way point“). Das befreit auch die schon oben stehenden in alten Spielständen.
  - `AI_Teleport(Rukhar,"TAVERNE")` nennt keinen vorhandenen Punkt. Die Engine nahm den ersten Namen, der das Wort
    enthält, einen Ablagepunkt für Gegenstände weit oben. Jetzt gehen Wegpunkte vor.

  Geprüft durch Laden zweier Spielstände in Testläufen mit protokollierten Positionen: Beide kommen herunter, Orlan
  erreicht seinen Platz in der Taverne, Rukhar läuft zum See, wird zurück zur Taverne versetzt und folgt seinem
  Tagesablauf. **Nicht geprüft:** ob Rukhar sich danach ansprechen lässt, und die Wirkung der Änderungen auf Klettern
  und Wege anderswo und in anderen Mods. In den Testläufen wurden auch einige weit entfernte NPCs versetzt.
- Offen: Das Türblatt versperrt Orlan weiter kurz den Weg, und Rukhar öffnet in seinem Zustand keine Türen. Beide
  stehen dann bis zu 20 Sekunden an der Tür.

- 🤖 **Boltan und Canthar finden nicht zum Gefängnis** (Quest „Sarah“). Canthar folgt Boltan, und beide liefen dabei
  mit `AI_GotoNpc` geradeaus aufeinander zu, ohne Wegnetz. Im Spielstand stehen sie senkrecht übereinander, Boltan im
  Obergeschoss, Canthar darunter: Keiner kommt an, und alle weiteren Befehle beider warten. Jetzt gilt für alle Spiele
  und Mods: Geht es zu einer Person nicht geradeaus (anderes Stockwerk, Wand, hängengeblieben), läuft die Figur über
  das Wegnetz zu einem Wegpunkt bei ihr. Wer als Mensch dabei 12 s stillsteht, wird an den nächsten Wegpunkt versetzt
  (Zeile im `log.txt`: „has not moved for 12 seconds on the way to“). **Nicht getestet.**

- 🤖 **Trialog der Wegelagerer auf der Brücke:** Der zweite Wegelagerer sprach nie, das Gespräch blieb nach dem ersten
  Satz stehen. `Npc_ExchangeRoutine` beendet die alte Routine, indem es deren Endzeit auf „jetzt“ setzt. Das
  unmittelbar folgende `AI_StartState` übernahm diese abgelaufene Zeit, der Gesprächszustand endete beim ersten
  Durchlauf. Eine abgelaufene Endzeit wird nicht mehr übernommen (gilt für alle Spiele und Mods).
- 🤖 **Sprecher reden nicht mehr durcheinander:** Außerhalb des Dialogfensters begann die nächste Zeile eines anderen
  Sprechers, während die vorige noch lief. Jetzt wartet er (gilt für alle Spiele und Mods).

  Beides geprüft in Testläufen ab einem Spielstand vor der Brücke, mit protokollierten Zeilen und Zeiten: alle 19
  Zeilen werden nacheinander gesprochen, beide kehren auf ihren Posten zurück. **Nicht geprüft:** der Ton (Testläufe
  ohne Audio), die späteren Brückengespräche und andere Mods.

- Die Boote im Hafen schaukelten rund 40-mal zu schnell; jetzt angemessen (vom Nutzer im Spiel gesehen, 25.12.2026).

- Untertitel auch für Sätze ohne Dialogfenster, wenn die Heldin spricht oder angesprochen wird (Brücke; nicht getestet).

- Stadttor: Die Heldin geht erst zurück, wenn die Wache ausgesprochen hat (nicht getestet).

- 🤖 **Vierergespräch mit den drei Goblin-Bossen im Dämonenturm:** Über den Untertiteln ihrer Sätze untereinander
  stand der Name doppelt, weil der Mod ihn schon in den Satz schreibt. Die Engine setzt ihn dann nicht mehr darüber.
  Gemeldet war nur, dass das Gespräch „nicht ordentlich läuft“. In einem Testlauf ab einem Spielstand davor lief es
  bis zum Ende durch (Reihenfolge der Sätze, Kamerawechsel, Auswahl). **Offen:** was genau störte; Ton und das
  Aussehen der Untertitel sind nicht geprüft.

## Offen oder gemeldet

- Jägerhütte am See beim Großbauern, Sitzen und Schlafen 🤖 (Bildschirmfotos vom 25.12., 22:42 und 22:43):
  - **Schlafen auf dem Boden ist so vorgesehen.** Die Tagesabläufe von Buster und dem Söldner lassen beide nachts
    neben den Bänken schlafen (`TA_SLEEP_GROUND`); Erol hat das Bett in der Hütte.
  - **Neben der Bank sitzender Söldner: nicht nachgestellt, Ursache offen.** Ab 20 Uhr steht er laut Tagesablauf und
    isst. Auf dem Bild hat er an der Stelle, an der er dann steht, die Sitzhaltung der Bank und Käse in der Hand.
    Testläufe mit vielen Zeitsprüngen (`set time`), nah und fern, ergaben nur richtige Plätze. Gebraucht wird ein
    Spielstand (F5), während er so sitzt.
- Schlafende: Zwei Söldner knien auf ihren Betten mit dem Gesicht zur Wand, mit Waffen auf dem Rücken (Bildschirmfoto
  vom 23.12., nach einem Schnellladen). **Nicht nachgestellt:** In den geladenen Spielständen liegen die Söldner an den
  Betten `VEL_BED_MERCENARY` richtig (Bett im Zustand 1); knien sah man nur kurz beim Hinlegen und Aufstehen. Ursache
  offen. Gebraucht wird ein Spielstand, der gespeichert ist, während sie knien.

- Taste `M` bricht das Intro ab (Funktion der Mod).
- Sterbelaut von Velaya klang männlich (gemeldet, Stand nicht vermerkt).
- Der „Irre“ (`VEL_21_IRRER`) sprach die Heldin beim ersten Mal unsichtbar an, beim nächsten Mal war er zu sehen
  (gemeldet 25.12.). **Ursache vermutlich:** In den Spielständen der Nacht vom 25. auf den 26.12. fällt er ohne Ende
  unter die Welt (bis 700 000 m tief, zuerst nahe `NW_TROLLAREA_PATH_70`). Beim Versetzen an einen Wegpunkt blieb die
  Fallgeschwindigkeit erhalten, er ging am neuen Ort sofort wieder durch den Boden. Jetzt beendet jedes Versetzen
  (`AI_Teleport`, Tagesablauf, Befreien Festhängender) den Fall, und wer 200 m tief gefallen ist, kommt an seinen
  Wegpunkt zurück (`log.txt`: „fell out of the world“). Auch alte Spielstände werden so geheilt. Warum er das erste Mal
  durchfiel, ist offen. **Nicht getestet.**
- Seit dem Fall-Fix tauchte der „Irre“ dauernd auf (gemeldet 26.12.). **Ursache:** Sein Tagesablauf (`ZS_IRRER`) schickt
  ihn, sobald er einmal bei seinem Wegpunkt war, mit `AI_GotoNpc` zum Helden, ohne Entfernungsgrenze. Die Mod verlässt
  sich darauf, dass Gothic solche Abläufe nur in der Nähe des Helden ausführt; hier folgte er ihm durch die ganze Welt.
  Jetzt gibt jeder, der nicht zur Gruppe gehört, das Hingehen auf, wenn der Held mehr als 60 m weg ist, und steht
  wieder am Ort seines Tagesablaufs, sobald niemand hinsieht (`log.txt`: „has lost the hero“). Der Abstand des Originals
  (etwa 50 m) ist nicht nachgeprüft. **Nicht getestet.**
- Wache am Marktplatz fehlte, nur ein gelblicher Lichtfleck (Bildschirmfoto 26.12., 00:46). **Nicht nachgestellt.**
  In den Spielständen davor und danach stehen alle Wachen an richtigen Plätzen; die Wache mit `FP_STAND_GUARDING_MARKT_01`
  geht eine Streife zwischen `NW_CITY_MERCHANT_PATH_36` und `_27`. Für das nächste Mal schreibt `log.txt` einmal je
  Person „near and in view but not drawn“, wenn jemand nahe und im Bild ist, aber kein Körpermodell hat oder sein Modell
  nicht bei ihm liegt. Fehler erst in der Grafikkarte (Verdeckungsprüfung) erfasst diese Zeile nicht.
- Ältere Mod: Ein Teil der Bäume hat keine Windbewegung in den Daten; dafür gibt es eine zuschaltbare Option.

## Feuer, Rauch und Hitze 🤖

- Durchsicht der Moddaten (Partikel- und Zaubereffekte, Texturnamen) am 24.12.2026 für Hitzeflimmern und Wind an Flammen
  ([../weather-water.md](../weather-water.md#heat-haze-and-wind-on-flames-)); in dieser Mod nicht im Spiel angesehen.
- Eigene Feuer-Partikeleffekte der Mod: `MFX_CHAOS_EXPLOSION_*`, `MFX_CHAOS_FRING*`. `FIRE_MODEL_BIGWISP`, `FIRE_MODEL_GHOST` und `FIRE_MODEL_SEKTI` sind Irrlichter und Geister, kein Feuer, und bleiben ohne Flimmern und Wind. Rund 28 eigene Bildschirmblenden (`SCREENBLEND_*`, `TALDER_NEBENWIRKUNGEN_*`) sind Erzählblenden und Rauschwirkungen, kein Hitzeflimmern.

## Die Schlacht der Geister auf dem Weidenplateau 🤖

Gemeldet am 26.12.2026: Orks und Menschen kämpfen nicht gegeneinander. **Nicht von einem Menschen getestet.**

- **Aufbau der Mod:** Alle Geister, Paladine wie Orks, haben die Gilde Bandit und sind damit Verbündete. Den Kampf
  liefern drei eigene Zustände (`ZS_ATTACK_ORK_01` bis `_03`): Drei Paladingeister (darunter Garonds Geist) greifen je
  einen Orkgeist an, wenn er näher als 10 m ist, von 23 bis 4 Uhr. Die übrigen Geister kämpfen nicht.
- **Fehler der Engine:** `B_Attack` setzt das Ziel und startet `ZS_Attack`. Aus der Schleife eines Tagesablaufs heraus
  gibt es kein `other`, `B_ValidateOther` setzte dann das Ziel auf nichts, und der Angriff endete sofort wieder. Aus dem
  Spielstand abgelesen. Jetzt nimmt ein Angriffszustand ohne `other` das gesetzte Ziel (gilt für alle Spiele und Mods).
- **Erwartetes Verhalten:** Beide Seiten sind gegen die Waffen unverwundbar (so in den Daten der Mod), die Zweikämpfe
  laufen also ohne Tote bis zum Morgen. Die Orkgeister wehren sich, sobald sie getroffen werden.

## Die „Missions-Rüstung“ lässt sich nicht mehr plündern

`ITAR_MISSIONFLAG` markiert Körper, die die Mod nicht entfernen will (vom Nutzer an toten Orks und Paladinen gefunden);
laut Beschreibung soll der Held sie nicht nehmen können. Rüstungen mit Missionsflag sind jetzt nicht mehr plünderbar
(`Item::isLootable`). Bereits genommene bleiben im Inventar. **Nicht getestet.**

## Ausnahmen für Fackeln

Brahim (`VLK_437_BRAHIM`) winkt vom Berg der Diebesinsel und trägt keine Fackel (Liste `noTorch` in
`worldobjects.cpp`, je Mod erweiterbar). **Nicht getestet.**

## Goblins nach der Quest am Turm von Xardas

Der Mod setzt beim Questbeginn 32 Goblin-Wachen ein, `B_RemoveGobbos` entfernt nur 16 davon und die Bosse; die übrigen
bleiben stehen. Lücke im Mod, kein Engine-Fehler. Am 26.12. vom Nutzer entschieden: so lassen.

Am 26.12. vom Nutzer im Spiel gesehen: die Geister kämpfen („klappt“).

## Constantinos zweiter Trank

`USEITPO_CONST_MANA` verlangt einen Raum ohne Besitzer, meldet aber „draußen trinken“. Ausnahme: Für diese Funktion zählt
der freie Himmel als niemandes Raum (vom Nutzer: im Original ging es draußen). **Nicht getestet.**

## Wirkung von Sumpfkraut und Constantinos zweitem Trank 🤖

Gemeldet am 26.12.2026: Die Effekte vom Sumpfkraut und vom Trank zeigen sich nicht. **Nicht von einem Menschen
getestet, auch nicht in einem Testlauf.** Alle Änderungen gelten für alle Spiele und Mods.

- **Trank, Ursache:** `SEKTI_PLAYER_SLOW` (Heldin auf 75 %) und `SEKTI_MORPH` (Bild verzerrt) haben die Dauer -1, sie
  sollen bis `Wld_StopEffect` laufen. Die Engine löschte solche Effekte an einer Figur im nächsten Bild. Jetzt bleiben
  Bildschirm- und Zeiteffekte dieser Art, werden mit der Figur gespeichert und bei erneutem Start (das Skript tut das
  nach jedem Gespräch) ersetzt statt gestapelt. Damit erscheint auch `DEMENTOR_FX` (Verdunkelung mit Stimme), das aus
  demselben Grund fehlte. Beben (`FX_EarthQuake`, ebenfalls -1) sind ausgenommen, weil kein Skript sie beendet; sie
  zeigen sich an Figuren weiterhin nicht.
- **Sichtfeld:** `morph.fov` nennt ein Sichtfeld (Sumpfkraut 120×90°, Trank 80×50°, normal 90×67,5°) und ein Tempo.
  Beides wurde eingelesen und nicht benutzt. Jetzt gilt es. Der Bezug auf 90×67,5° ist eine Annahme über das Original.
- **Sumpfkraut:** Verlangsamung auf die halbe Geschwindigkeit für 30 s Spielzeit. Im Code war dafür kein Fehler zu
  finden; neu ist nur das weite Sichtfeld. Außerdem konnte das Partikel-Ende einer Animation den ersten Skript-Effekt
  der Figur mit abräumen; das ist ausgeschlossen (bei der Rauch-Animation selbst trat es den Daten nach nicht auf).
- **Kommentare der Heldin zum Trank:** Der erste kommt nach etwa 5 s, der zweite („das ist nicht normal“, danach die
  Gesprächszeile bei Constantino) erst nach etwa 100 s Spielzeit ohne Gespräch. Das zählt das Skript selbst, der
  Zähler steht im Spielstand. Im letzten Protokoll mit dem ersten Kommentar endete die Sitzung nach weniger als einer
  Minute; ein Engine-Fehler war dafür nicht zu finden.
- **Unterschiede zum Original:** Nach dem Laden kehren nur unbegrenzte Effekte zurück, ein laufendes Sumpfkraut nur als
  Verlangsamung ohne Sichtfeld. `Wld_StopEffect` beendet weiterhin alle Bildschirmeffekte derselben Art.

Am 27.12. vom Nutzer im Spiel gesehen: „Trank hat geklappt“.

## Der Widerstandstrank wirkt erst nach Verwandlung und Rückverwandlung 🤖

Gemeldet am 29.12.2026: Beim zweiten Trank kam der Schutz sofort. **Nicht von einem Menschen getestet, die Verwandlung
auch in keinem Testlauf.** Gilt für alle Spiele und Mods.

- **Ablauf laut Mod** (`USEITPO_CONST_ARMOR`, `VEL_SCHLEIFE_025`): 120 s Zeit, sich in einen Drachensnapper zu
  verwandeln (`AIVAR[AIV_MM_REAL_ID]` = `ID_DRAGONSNAPPER`), dann zurück; erst danach +10 auf alle Schutzwerte.
- **Ursache:** Beim Rückverwandeln behielt die Engine die `AIVAR` der Kreatur, also auch ihre Kennung. Der Held galt
  für die Skripte weiter als Drachensnapper, auch beim Aussehen für Feinde und Zauber (`C_NpcIsEvil`,
  `C_CanNpcCollideWithSpell`). Jetzt kommt die eigene Kennung zurück.
- **Alte Spielstände:** Beim Laden wird die Kennung des Helden (`PC_HERO`, nicht verwandelt) auf 0 gesetzt. Ein schon
  zu früh erhaltener Bonus bleibt.

## Die Zeremonie bei der Erhebung in den Adel 🤖

Gemeldet am 29.12.2026: „Skriptfehler bei der Adlig-Nennung“, einmal lief die Zeremonie, einmal fiel sie aus. **Nicht von
einem Menschen getestet.**

- **Zeremonie fiel aus.** Nach der letzten Erfolgsmeldung endet das Gespräch und Andre wechselt in den Zustand der
  Zeremonie (`ZS_DO`). Das Ende des Gesprächszustands (`ZS_Talk_End`) verlangt selbst einen Zustand, wenn der Held in
  einem Raum steht, der Andre etwas angeht (Rathaus): „den Spieler beobachten“. Das ersetzte die Zeremonie, bevor sie
  begann. Stand der Held außerhalb des Raums, lief sie. Jetzt gilt der Zustand, den das Skript mit `AI_StartState`
  verlangt (gilt für alle Spiele und Mods, nur für das Ende eines Gesprächs). Das Wegklicken der Sätze war nicht die
  Ursache: Mit übersprungenen Sätzen lief sie in Testläufen ebenso.
- **Kniefall.** Velaya stand nach dem Niederknien sofort wieder auf, weil die Steuerung sie auch während der Kamerafahrt
  in die Ruhehaltung setzte. Jetzt bleibt eine sitzende oder kniende Haltung, solange die Kamera einer Szene die
  Steuerung sperrt.

## Nach dem Laden wieder „Gildenlos“ 🤖

Gemeldet am 30.12.2026. Aus Skripten und Spielständen erschlossen, die Behebung ist **nicht im Spiel geprüft**.

- **Laut Skript** ist „Freifrau“ (ab Kapitel 3) oder „Bürgerin“ keine Gilde, sondern ein neuer Name für die Gildenzeile
  (`TXT_GUILDS[0]`, sonst „Gildenlos“). Gesetzt wird er bei der Erhebung und erneut in `INIT_GLOBAL`.
- **Engine-Fehler.** Der Name ist eine Konstante und steht nicht im Spielstand. Nach dem Laden rief die Engine
  `INIT_GLOBAL` nur für Mods mit Ikarus auf, der Titel fiel deshalb auf „Gildenlos“ zurück. Jetzt läuft `INIT_GLOBAL`
  nach jedem Laden (gilt für alle Spiele und Mods). Alte Spielstände brauchen nichts weiter.
- **Nachtrag.** Auch `INIT_<Welt>` läuft jetzt nach jedem Laden, siehe [Durchsicht der Mods](../mods.md#durchsicht-der-mods-auf-die-fehler-aus-velaya-).

## Die Wachen am abgeriegelten Hafenviertel warnen nicht 🤖

Gemeldet am 30.12.2026 (Kapitel 3, nach Ausbruch der Blattern). **Nicht im Spiel geprüft.**

- **Laut Skript** (`ZS_BLATTERN_WACHE_LOOP`, fünf Schützen): Zwischen 10 und 13 m Abstand ruft die Wache eine Warnung
  (höchstens alle 30 s), unter 10 m legt sie an, unter 8 m oder nach einem früheren Schuss schießt sie. Sie muss den
  Helden dafür sehen.
- **Ursache.** Die Schleife eines Zustands lief nur einmal je Wahrnehmungszeit der Figur. Diese Wachen setzen keine,
  also galt der Vorgabewert von 5 s (so auch im Spielstand). In 5 s ist der Streifen von 3 m längst durchquert.
- **Behoben.** Eine Zustandsschleife läuft jetzt mindestens einmal je Sekunde (gilt für alle Spiele und Mods; die
  Wahrnehmungen selbst sind unverändert). Wie oft das Original sie ausführt, ist nicht geprüft. Wer rennt, kann den
  Streifen auch bei 1 s noch überspringen.

## Der Kapitän des Totenschiffs greift nach dem Gespräch nicht an 🤖

Gemeldet am 30.12.2026. **Nicht im Spiel geprüft**, aus Skripten und Spielständen erschlossen.

- **Laut Skript** (`DIA_VEL_OBERZOMBI_234_INFO`) endet das Gespräch mit `B_Attack(..., AR_KILL, ...)`.
- **Engine-Fehler.** `ZS_Attack_End` ruft `AI_RemoveWeapon`. `Zombie.mds` hat keine Animation zum Wegstecken der Fäuste,
  der Befehl wartete deshalb für immer, und der Kapitän kehrte nie in seine Routine zurück. Jetzt stecken Monster ihre
  Waffe ohne Animation weg.
- **Lücke im Mod-Skript.** `ZS_Attack` bricht sofort ab, wenn `AIV_FightDistCancel` 0 ist, und
  `B_SetVisuals_Zombie_Captain` setzt den Wert nicht. Die Engine setzt beim Start von `ZS_Attack` für ein Monster ohne
  Wert `FIGHT_DIST_CANCEL` ein. Das geht über das Verhalten nach den Skriptdaten hinaus; wie das Original sich hier
  verhält, ist nicht geprüft.

## Zombieleichen bleiben in der Luft, wenn das Totenschiff verschwindet 🤖

Gemeldet am 30.12.2026. Am Spielstand belegt, die Behebung ist **nicht im Spiel geprüft**.

- **Ursache.** Das Schiff fährt als Schieber zurück an seinen Parkplatz im Himmel und nimmt die Leichen an Deck mit
  (in den Spielständen um genau den Weg des Schiffs angehoben). Das Schiff wird dort nicht gezeichnet, die Leichen
  wurden es. Die Skripte der Mod entfernen sie nicht, und die Engine entfernt von sich aus keine Leichen.
- **Behoben.** Für Tote gilt dieselbe Höhengrenze wie für das Schiff, sie verschwinden mit ihm. Was sie bei sich haben
  und nicht geplündert ist, ist damit verloren, wie alles andere an Bord. Außerdem fallen Tote jetzt, wenn der Boden
  unter ihnen verschwindet; bisher blieben sie dort liegen, wo er gewesen war.

## Nach dem Schlafen plötzlich auf der Dracheninsel 🤖
  Vom Nutzer im Spiel gesehen (30.12.): nach dem Schlafen kein Teleport mehr zur Dracheninsel.

Gemeldet am 30.12.2026. Am Log und an den Moddaten belegt, die Behebung ist **nicht im Spiel geprüft**.

- **Ablauf.** Ist Thorbens Termin für das Haus erreicht, stößt das Skript (`B_RefreshArmor`, aus der Dauerschleife
  `VEL_SCHLEIFE_025`) die Triggerliste `THORBENS_HAUS_EINRICHTEN` an. Sie hat einen leeren Eintrag.
- **Engine-Fehler.** Ein Ereignis mit leerem Ziel erreichte alle Objekte ohne Namen, darunter den namenlosen
  Levelwechsel auf dem Schiff der Paladine (nach `DragonIsland.zen`). Jetzt erreicht es niemanden.
- **Spielstände** von vor dem Termin brauchen nichts weiter: Mit der Behebung wird zum Termin nur das Haus eingerichtet.
## Die Armbrüste der abgezogenen Pestwachen bleiben liegen 🤖

Gemeldet am 30.12.2026. **Nicht von einem Menschen geprüft.** In einem Testlauf mit `B_RemoveNpc` auf die fünf
Schützen blieben ohne die Behebung zwei Militärarmbrüste liegen (dieselben wie im Spiel), mit ihr keine.

- **Laut Skript.** Mit `DIA_VEL_LORDANDRE_623_INFO` nimmt `B_RemoveNpc` die fünf Schützen aus dem Spiel: Es reiht
  `AI_Teleport("TOT")` ein und tötet die Figur im selben Aufruf. Die Skripte geben die Waffe nirgends an den Helden.
- **Engine-Fehler.** Der Tod ließ die gezogene Waffe an Ort und Stelle fallen, obwohl die Figur gleich darauf nach
  `TOT` kam. Die Armbrüste lagen am Posten und ließen sich nehmen (im Spielstand zwei Stück).
- **Behoben.** Wer so aus dem Spiel genommen wird, lässt weder Waffe noch Schild oder Fackel fallen (gilt für alle
  Spiele und Mods, `B_RemoveNpc` gehört zum Grundspiel). Wer im Kampf stirbt oder bewusstlos wird, verliert sie wie
  bisher. Wie sich das Original hier verhält, ist nicht geprüft.
- **Alte Spielstände.** Bereits liegende Armbrüste bleiben liegen: Am Spielstand ist nicht zu unterscheiden, ob sie
  beim Abzug oder früher nach einem Niederschlag gefallen sind. Ein Spielstand von vor dem Gespräch mit Lord Andre
  zeigt das Problem nicht mehr.

## Licht in Velayas Haus 🤖

Sobald das Haus fertig ist (`MIS_VELAYA_HOUSE` = 2), brennen dort nachts Kerzen und Fackeln und ab 17 Uhr die Kamine,
auch ohne jemanden im Haus (`homeLights`, siehe [Komfort](../comfort.md#licht-im-eigenen-haus-homelights-an-)). Die Mod
weist dem Helden keinen Raum zu, das Haus hat im Level keinen Portalraum, und kein Ding darin nennt einen Besitzer.
**Nicht im Spiel geprüft.**

## Sachen abgeben nach Larius' Höhle 🤖

Nachdem die Heldin Larius in die Höhle gefolgt ist (Beginn von Kapitel 4), soll ihr alles abgenommen und in eine
Truhe gelegt werden (`SENTENZA_CHEST`). Bis 30.12.2026 blieb alles im Inventar: Das Skript holt die Sachen einzeln
mit `Npc_GetInvItemBySlot(HERO, 0, 0)`, und Kategorie 0 hieß bei uns „nichts“. Sie heißt jetzt „alle Gegenstände,
Plätze ab 0 gezählt“. Dazu gehören auch angelegte Rüstung, Waffen, Ringe, Runen und das Gold (so vom
Nutzer als Soll genannt). Gebaut, aus den Skripten abgeleitet, **noch nicht im Spiel geprüft**. Ein Spielstand, in dem die
Stelle schon vorbei ist, holt das nicht nach.

## Wachen an der Minecrawlerhöhle 🤖

Raoul schickt die Heldin mit einem Knüppel in die Höhle; die Wachen am Eingang greifen an, wer nach dem Gespräch noch
nahe steht. Bei uns galt das Gespräch als beendet, bevor die Heldin losgelaufen war. Seit `ad0d10a7` gilt es erst als
beendet, wenn sie dort ist, wohin es sie schickt. Vom Nutzer am 31.12.2026 im Spiel gesehen: Velaya kommt lebendig in
die Höhle.

