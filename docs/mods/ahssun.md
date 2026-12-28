# Legend of Ahssûn (Spine 265, Version 1.2.0) – was in OpenGothic nicht geht

Stand 28.12.2026. 🤖 Gefunden durch Lesen der übersetzten Skripte (ZenKit) und der Fehlliste (`gaps.tsv`,
`log.txt`); nicht durch Spielen. Nichts hier ist von einem Menschen im Spiel geprüft. Ohne Spoiler.

Herkunft der Befunde: **Log** = in der Fehlliste eines Spiellaufs gesehen; **Skript** = im Skript gefunden,
wahrscheinlich; **Verdacht** = nicht nachgewiesen.

## Behoben (Zweig `modgaps`, noch nicht im Spiel gesehen)

| Was der Spieler merkt | Ursache | Herkunft |
|---|---|---|
| **Keine Quest galt je als „läuft“ oder „erledigt“**: Gesprächsangebote, die davon abhängen (im Skript rund 1700 Abfragen), erschienen nicht oder falsch | `LOG_GetTopicStatus` liest das Tagebuch aus dem Speicher der Original-Engine | Log |
| Aufgaben, bei denen ein Ding an einem Ort abgelegt wird, ließen sich nicht abschließen | Haken in `oCNpc::DoDropVob` | Log (Haken) |
| Flaschen und Eimer ließen sich im Wasser nicht füllen, Sammeln im Wasser und Reaktionen auf Schleichen fehlten | `Npc_GetWalkMode` | Log |
| Gift- und Pfeileffekte unsichtbar | Extern `AI_PlayFX` fehlte | Skript |

Wer schon angefangen hat: Die Zustände der Quests stehen im Spielstand, sie gelten also sofort. Gespräche, die bisher
fehlten, können jetzt auftauchen.

## Offen, nach Auffälligkeit

| Was der Spieler merkt | Was der Mod tut | Herkunft, Sicherheit | Aufwand |
|---|---|---|---|
| Im Faustkampf lassen sich Waffen und Zauber ziehen | Haken beim Ziehen der Waffe | Log, hoch | klein |
| Unsterbliche Figuren lassen sich angreifen, als wären sie es nicht; Schleichen rückwärts, Seitwärtsschritte und Springen fallen in fremden Räumen niemandem auf | Haken der Kampf- und Bewegungssteuerung | Log, hoch | je klein |
| Dinge lassen sich ablegen, die der Mod festhalten will | Haken `_CanDropItem` | Log, hoch | klein |
| Das Tagebuch öffnet sich auch ohne den Gegenstand Tagebuch | Haken beim Öffnen | Log, hoch | klein |
| Erfolg für gesammelte Pflanzen zählt nicht | Haken beim Aufheben | Log, hoch | klein |
| Anzeigen (Leben, Mana) bleiben in Szenen sichtbar, in denen der Mod sie ausblendet | `SETSHOWPLAYERSTATUS` | Log, hoch | klein |
| Munitionswechsel beim Anlegen von Bogen oder Armbrust greift nicht | Haken `UpdateEquipUnequip` und `EquipItem` | Skript, mittel | klein |
| Kameraeffekt zur Eislandschaft fehlt | Kameraobjekt `CAMERA_ICELANDSCAPE` nicht umgesetzt | Log, hoch | unbekannt |
| `Npc_KnowsPlayer` liefert immer „nein“ (5 Gesprächsstellen) | Extern fehlt; was das Original genau prüft, ist nicht belegt | Skript, Folge unsicher | klein, sobald die Bedeutung geklärt ist |
| Eine Glocke ist unsichtbar | `GLOCKE_LOA.MDS` wird nicht geladen, obwohl die übersetzten Dateien da sind | Log, Ursache offen | klein bis mittel |
| Kissen, Stalagmit, Apfel und Palme fehlen an einzelnen Stellen | Tippfehler in den Netznamen der Welt; im Original vermutlich auch so | Log | klein |
| Gamepad vibriert nicht bei Erdbeben | Haken auf Erdbeben-Auslöser | Log | nicht lohnend |

Freies Zielen (Gothic Free Aim) liegt dem Mod bei; seine rund 40 Haken werden bewusst nicht bedient, OpenGothic
zielt selbst (`[PATCHES] freeAimAll`, siehe [../comfort.md](../comfort.md)). Kritische Treffer und wiederverwendbare
Pfeile aus GFA fehlen damit.

## Geprüft

Nur ein kurzes Laden eines Spielstands im Testfenster: kein Absturz, die fehlgeschlagenen Lesezugriffe für
Questzustand und Gangart stehen nicht mehr in der Fehlliste. Kein Gespräch, kein Ablegen, kein Effekt wurde
ausgelöst.

## Nicht untersucht

Die Welten wurden nicht Objekt für Objekt durchgesehen. Die in `LoA.ini` genannten Archive `LoA_Speech*.mod` und
`LoA_Patch*.mod` liegen in keiner der beiden Spine-Kopien; ob ihr Inhalt in `LoA.mod` steckt, ist offen.
