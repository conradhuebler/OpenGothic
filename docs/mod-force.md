# Schalter, die eine Mod festlegt

KI-erstellt, mit einem Offline-Test geprüft, noch von keinem Menschen getestet.

Eine Mod kann Schalter des Abschnitts `[PATCHES]` festlegen, solange sie läuft. Die Werte des Spielers in seiner
`Gothic.ini` werden dabei nicht überschrieben und gelten ohne die Mod wieder. Im Menü *Mod-Optionen* steht hinter
einem festgelegten Eintrag „(Mod)“, er ist grau und nicht änderbar, die Hilfezeile sagt „Von der Mod festgelegt“.
Beide Modstarter nennen die in der Ini festgelegten Werte der ausgewählten Mod.

## In der Ini der Mod

In der Datei, mit der die Mod gestartet wird (`-game:MeineMod.ini`, im Ordner `System`):

```ini
[OPENGOTHIC_FORCE]
moonPhases=0
nightBrightness=80   ; dunklere Nächte
```

Erlaubt sind nur ganze Zahlen. Ein Wert außerhalb des Bereichs wird auf den Bereich gekürzt, ein unbekannter
Schlüssel abgelehnt; beides steht in `log.txt`.

## Aus den Skripten

Die Mod deklariert diese beiden Funktionen mit leerem Rumpf. So laufen ihre Skripte auch im Original, wo sie nichts
tun; OpenGothic ersetzt sie beim Laden.

```
func void OG_Force(var string key, var int value) {};
func void OG_Release(var string key) {};
```

- `OG_Force("nightBrightness",60);` legt einen Wert fest, auch über den der Ini.
- `OG_Release("nightBrightness");` nimmt ihn zurück, danach gilt wieder die Ini der Mod oder der Spieler.

Was Skripte festlegen, steht nicht im Spielstand. Es endet beim Laden eines Spielstands und bei einem neuen Spiel.
Wer es dauerhaft braucht, merkt sich den Zustand in einer eigenen Skriptvariable (die wird gespeichert) und setzt den
Schalter in `INIT_GLOBAL` neu:

```
var int NIGHTRAID_ACTIVE;

func void INIT_GLOBAL() {
  if (NIGHTRAID_ACTIVE) { OG_Force("nightBrightness",60); };
};
```

## Erlaubte Schlüssel

Die Liste mit den Bereichen steht in `common/utils/modforce.cpp`. Sie umfasst die Schalter für Spielverhalten und
Aussehen, auch Sichtweite und Wolken, die Rechenzeit kosten. Nicht festlegbar sind Größen der Oberfläche, Autosave,
Tasten, Protokolle, alle anderen Abschnitte der Ini und alles, was eine Datei oder ein Programm nennt.
`compass`, `stats` und `sprint` bringen Bilder oder Animationen aus Spine-Patches mit; fehlen die, wirkt der Schalter
ohne sie. Die Modstarter laden die installierten Patches auch für in der Ini festgelegte Schalter.
