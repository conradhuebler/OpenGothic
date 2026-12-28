# The Chronicles of Myrtana: Archolos 2.0 – was in OpenGothic nicht geht

Stand 28.12.2026. 🤖 Gefunden durch Lesen der übersetzten Skripte beider Ausgaben (ZenKit) und der Fehllisten
(`gaps.tsv`, `log.txt`); nicht durch Spielen. Nichts hier ist von einem Menschen im Spiel geprüft. Ohne Spoiler.

Die erste Ausgabe ruft keine Engine-Funktion auf, die fehlt und im Spiel auffiele. 2.0 verlegt dagegen viel in die
Skripte, was dort neu an Stellen der Original-Engine hängt: rund 40 unbeantwortete Haken (`HookEngine`) und gut 30
neue Funktionsaufrufe an festen Adressen.

Herkunft der Befunde: **Log** = in der Fehlliste eines Spiellaufs gesehen; **Skript** = im Skript gefunden,
wahrscheinlich; **Verdacht** = nicht nachgewiesen.

## Behoben (Zweig `modgaps`, noch nicht im Spiel gesehen)

| Was der Spieler merkt | Ursache | Herkunft |
|---|---|---|
| Glücksspiele (Becherspiel, Drei in einer Reihe, Würfel) zeigen nichts an | `Npc_GetCurrentMob`, `Npc_GetMobByVobName`, `Mob_StartAnimation` | Skript |
| Verstärkungen, Lichtzauber und Brennen ohne sichtbaren Effekt, und Effekte, die bleiben sollten zu gehen, gehen nicht | `Npc_AddEffect`, `Npc_RemoveEffect` | Log (`OCNPC__REMOVEEFFECT`) |
| Brennen, Geistmagie und „Mindestschaden“ werfen niemanden bewusstlos | `Npc_DropUnconscious` | Skript |
| Werte und Texte von Gegenständen ohne die Boni des Gelernten (etwa Heilung durch Essen) | `C_Item.magic` wurde nie aufgerufen | Log (Haken) |
| Körper durchsuchbar, die der Mod verschlossen hält | Haken in `OpenDeadNPC` | Log (Haken) |
| Intro und Abspann ohne Untertitel (polnische Sprachausgabe) | Untertitel aus `INTROKM.SRT`, `OUTROKM.SRT` | Skript, Dateien |
| Kein Geräusch beim geknackten Schloss | Extern `AI_Snd_Play3D` fehlte | Skript |

Grenzen: Die Untertitel erscheinen nur, wenn eine Welt geladen ist (die Texte stehen in den Skripten), und folgen
der Einstellung für Untertitel. Werte bereits getragener Gegenstände werden beim Öffnen des Inventars neu berechnet.

## Offen, nach Auffälligkeit

| Was der Spieler merkt | Was der Mod tut | Herkunft, Sicherheit | Aufwand |
|---|---|---|---|
| Bestiarium und Kopfgeldliste im Tagebuch bleiben leer oder fehlen | eigene Menüseiten über Haken in `zCMenuItem*` und `oCMenu_Log` | Log, hoch | groß: Menüobjekte der Engine nachbilden |
| Eingestürzte Brücken, Wände, Steine und Adern bewegen sich nicht | `MORPHMESH_STARTANIMATION` auf Objekten der Welt; die Kollision wird getrennt geschaltet | Skript, hoch für die fehlende Bewegung | mittel: Objekt nach Namen suchen, Morph-Animation abspielen und am Ende halten |
| Kein Vorschaubild beim Überfahren einer Antwort (Barbier, Hauseinrichtung, ein Rätsel, Brettspiel) | Haken in `oCInformationManager::Update` liest die markierte Antwort | Log, hoch | mittel bis groß |
| Speichern geht, wo der Mod es sperrt (Kämpfe, Kamerafahrten, Ende) | Haken in `CGameManager::MenuEnabled` | Log, hoch | klein; vorher entscheiden, ob Speichersperren gewollt sind |
| Regen setzt an Story-Stellen nicht ein | `STARTRAINNOW` | Skript, hoch | klein bis mittel, an das eigene Wetter anbinden |
| Himmel wird in einer Gegend nicht dunkel | Schreiben in den Himmelsregler der Engine | Log, mittel | klein |
| Pfeile treffen Figuren, die sie nicht treffen sollen | Haken in der Pfeilkollision setzt die Trefferchance auf 0 | Log, hoch | klein bis mittel |
| Armbrust lädt trotz Können so schnell wie ohne; zusätzlicher Kombo-Schlag fehlt; Sonderbonus beim Schlossknacken fehlt | weitere Haken | Log, hoch | je klein |
| Flötenmusik läuft weiter, nachdem der Spieler aufgehört hat | `STOPALLSOUNDSBYNPCSLOT` | Log, mittel | klein |
| Balken der Lebensanzeige bleiben beim Abblenden stehen; Zusatzbalken für Überheilung fehlt | liest die Balken der Engine aus dem Speicher | Log, hoch | klein |
| „Wichtige Gegenstände“ beim Handel nicht geschützt | liest Inventare als Liste der Engine | Log, mittel | mittel |
| Tasten zum Überspringen von Logbuch- und Lokalisierungs-Plugins (`zLocalizedLogEntries`) | Windows-Plugin | Verdacht | nicht geprüft |

Ohne Bedeutung für das Spiel: Cheats, Konsole, Zwischenablage, Dateizugriffe, Abspann-Menü, Meldungen beim Aufheben
unter Wasser.

## Geprüft

Nur ein kurzes Laden eines Spielstands im Testfenster: kein Absturz, die behobenen Haken und Aufrufe, die schon
beim Laden laufen, stehen nicht mehr in der Fehlliste. Kein Glücksspiel, kein Zauber, kein Video wurde ausgelöst.

## Nicht untersucht

Welten: 2.0 bringt `ARCHOLOS_ISLAND.ZEN` und `ARCHOLOS_ULRYK.ZEN` dazu; ihre Objekte wurden nicht durchgesehen.
`Union.vdf` ist komprimiert und wird nicht geladen (nur das Union-Gerüst). Beim Laden fehlt `FIRETREE_LARGE.ZEN`
(Log), welche Feuer das betrifft, ist offen.
