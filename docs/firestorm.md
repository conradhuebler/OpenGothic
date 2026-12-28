# Feuersturm: Wurfbewegung und Fläche

Status: KI-geschrieben. Gebaut, **im Spiel noch nicht angesehen, von keinem Menschen getestet.**

## Was die Daten verlangen (Grundspiel; Velaya hat dieselben Skripte und Effekte)

- Feuersturm (`SPL_FIRESTORM`) wird sofort gewirkt (`Spell_Logic_Firestorm` liefert `SPL_SENDCAST`), 100 Magieschaden
  (`SPL_DAMAGE_INSTANTFIRESTORM`), Gestenkürzel `FIB` wie der Feuerball.
- Für `FIB` kennt `HumanS.mds` nur `t_MagRun_2_FiBCast` → `s_FiBCast` → `t_FiBCast_2_FiBShoot` → `s_FiBShoot`, keinen
  direkten Übergang in den Wurf.
- Beim Aufschlag entsteht `spellFX_Firestorm_SPREAD` mit `emCheckCollision = 1` und den Partikeln
  `MFX_Firestorm_SPREAD_SMALL`: die Explosion ist selbst die Fläche.

## Was die Engine falsch machte

- Ohne den direkten Übergang sprang der Held in das Standbild `S_FIBSHOOT`; Ausholen und Wurf fehlten, der Zauber flog
  sofort.
- Die Fläche der Explosion war nur so groß wie die Austrittskugel der Partikel (`shpDim` 10, mit der Figur etwa 40 cm)
  und wuchs nicht mit den Flammen.

## Jetzt

- Sofortzauber ohne `T_MAGRUN_2_…SHOOT`, aber mit `…CAST`, laufen erst durch die Cast-Animation, dann durch den Wurf.
  Das gilt auch für NSCs.
- Explosionen mit `emCheckCollision` (nur Feuersturm, Pyrokinese und Schädel) reichen so weit, wie die Partikel fliegen
  (`velAvg` × Alter, höchstens die Lebensdauer; beim Feuersturm knapp 3 m). Jeder wird einmal getroffen; wen das
  Geschoss selbst traf, nicht ein zweites Mal. Freunde bleiben verschont wie beim Geschoss (`isFriendlyFire`).

## Annahmen (aus den Daten nicht bestimmbar)

- Dass das Original vor dem Wurf die Cast-Animation spielt, folgt nur aus dem Aufbau der `HumanS.mds`.
- Dass die Trefferfläche den Partikeln folgt, ist eine Annahme über `emCheckCollision`.
- Dass das direkte Ziel nur einmal Schaden nimmt, ist eine Setzung. Vorher konnte die Explosion es je nach Lage der
  kleinen Fläche ein zweites Mal treffen.
- Wände halten die Explosion nicht auf.

## Zu prüfen

`-devmode`, Konsole `insert ITSC_FIRESTORM` bzw. `insert ITRU_FIRESTORM`: Ausholen und Wurf sichtbar; Gegner in 1–3 m
um den Einschlag nehmen Schaden, weiter entfernte nicht; Feuerball unverändert.
