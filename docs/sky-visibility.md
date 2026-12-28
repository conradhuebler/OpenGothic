# Himmelslicht nach Ort (`[PATCHES] skyLight`)

🤖 KI-geschrieben. ⚙️ Der Rechenkern ist durch automatische Tests gedeckt (`SkyVisTests`) und gegen eine
Referenzrechnung gemessen (Abschnitt „Messung“). **Im Spiel hat es noch niemand gesehen:** der Shader ist übersetzt,
aber kein Bild wurde damit gezeichnet. Standard ist deshalb *aus*.

## Was es tut

Wie viel Tageslicht an einem Ort ankommt, wird einmal je Welt gegen die Geometrie der Welt ausgerechnet und
gespeichert. Das Spiel liest beim Zeichnen nur noch nach. Der Wert ersetzt zwei Annahmen:

- die Regel von „Dunkle Höhlen“ (`darkCaves`): Dachkarte, 17 Strahlen von der Kamera, Raumnamen;
- das überall gleiche „Licht von überall“ in geschlossenen Räumen, wenn das indirekte Licht aus ist.

Schalter: *Mod-Optionen → Licht, Feuer und Nacht → Licht und Dunkelheit → Berechnetes Himmelslicht*, `[PATCHES] skyLight` (0 oder 1, Standard 0).
Mit 0 bleibt alles, wie es war.

## Die Physik

Gesucht ist die Bestrahlungsstärke einer Fläche durch den Himmel. Die Gleichung dient dazu, aus der Geometrie allein
zu sagen, wie hell ein Ort ohne Lampe ist.

**Symbole.** $x$ ist ein Ort, $n$ die Flächennormale dort. $\omega$ ist eine Richtung, $d\omega$ das Raumwinkelelement.
$L(x,\omega)$ ist die Leuchtdichte, die aus Richtung $\omega$ bei $x$ ankommt. $E(x,n)$ ist die Bestrahlungsstärke der
Fläche. $V(x,\omega)$ ist die Sichtbarkeit: 1, wenn der Strahl von $x$ in Richtung $\omega$ den Himmel erreicht, sonst 0.
$\rho$ ist die Albedo, der Anteil des Lichts, den eine Fläche zurückwirft. $\theta$ ist der Winkel zwischen $n$ und
$\omega$, also $\cos\theta = n\cdot\omega$.

**Schritt 1, Definition.** Die Bestrahlungsstärke ist die Leuchtdichte, über die Halbkugel vor der Fläche summiert und
mit dem Kosinus gewichtet (Kajiya 1986):

$$E(x,n) = \int_{n\cdot\omega>0} L(x,\omega)\,\cos\theta\,d\omega$$

**Schritt 2, Zerlegung.** Ein Strahl erreicht entweder den Himmel oder trifft eine Fläche am Ort $y(\omega)$. Im ersten
Fall kommt die Leuchtdichte des Himmels $L_\text{sky}(\omega)$ an, im zweiten die, die jene Fläche zurückwirft:

$$E(x,n) = \underbrace{\int V\,L_\text{sky}\cos\theta\,d\omega}_{E_\text{dir}} + \int (1-V)\,L_\text{refl}(y,-\omega)\cos\theta\,d\omega$$

**Schritt 3, gleichmäßiger Himmel.** Angenommen wird ein Himmel mit überall gleicher Leuchtdichte $L_0$. Auf offenem,
ebenem Land sieht eine waagerechte Fläche die ganze Halbkugel, und das Integral von $\cos\theta$ über die Halbkugel ist
$\pi$:

$$E_0 = L_0\int_{\text{Halbkugel}}\cos\theta\,d\omega = \pi L_0$$

Geteilt durch $E_0$ bleibt vom direkten Anteil nur Geometrie übrig, der Himmelsanteil $v$:

$$v(x,n) = \frac{E_\text{dir}}{E_0} = \frac{1}{\pi}\int V(x,\omega)\,\cos\theta\,d\omega$$

$v$ ist 1 auf freiem Feld, 0 in einer geschlossenen Höhle.

**Schritt 4, Rückwurf.** Flächen streuen gleichmäßig in alle Richtungen (Lambert). Dann ist die zurückgeworfene
Leuchtdichte $L_\text{refl}(y) = \rho(y)\,E(y)/\pi$. Eingesetzt in Schritt 2 steht $E$ auf beiden Seiten. Schreibt man
$T$ für „einmal zurückgeworfen und wieder aufgesammelt“, ist die Lösung eine Summe:

$$E = E_\text{dir} + T\,E_\text{dir} + T^2 E_\text{dir} + \dots$$

Jedes Glied ist um etwa den Faktor $\rho$ kleiner als das vorige. Gerechnet wird bis zum sechsten Glied (schnelle
Stufe: bis zum dritten). Was darüber hinausginge, steht im Abschnitt „Messung“.

**Schritt 5, Schätzung mit Strahlen.** Von jedem Messpunkt gehen $N$ Strahlen in gleichmäßig verteilte Richtungen
$\omega_i$ der ganzen Kugel (Raumwinkel $4\pi$). Ein Strahl, der den Himmel erreicht, bringt $L_i = 1$. Trifft er eine
Fläche, läuft er von dort in eine zufällige Richtung weiter, mit dem Kosinus gewichtet, und sein Beitrag wird mit der
Albedo der getroffenen Fläche malgenommen. Erreicht er so den Himmel, ist $L_i$ das Produkt dieser Albedos; nach zu
vielen Würfen oder auf der Rückseite einer Fläche ist $L_i = 0$. Für eine Fläche mit Normale $a$ ist dann

$$\frac{E(x,a)}{E_0} \approx \frac{1}{\pi}\cdot\frac{4\pi}{N}\sum_{i=1}^{N} L_i\,\max(0,\ \omega_i\cdot a) = \frac{4}{N}\sum_{i=1}^{N} L_i\,\max(0,\ \omega_i\cdot a)$$

Der Faktor $4\pi/N$ ist der Raumwinkel, für den ein Strahl steht, $1/\pi$ kommt aus $E_0 = \pi L_0$.

**Schritt 6, sechs Richtungen.** Gespeichert wird dieser Wert für die sechs Achsenrichtungen $a \in \{\pm x, \pm y, \pm z\}$,
genannt $T_{\pm x}, T_{\pm y}, T_{\pm z}$ („ambient cube“, Mitchell, McTaggart und Green 2006). Für eine beliebige Normale
$n = (n_x, n_y, n_z)$ wird gemischt, je Achse mit dem Wert der Seite, auf die $n$ zeigt:

$$\frac{E(x,n)}{E_0} \approx n_x^2\,T_{\operatorname{sgn}(n_x)x} + n_y^2\,T_{\operatorname{sgn}(n_y)y} + n_z^2\,T_{\operatorname{sgn}(n_z)z}$$

Die Gewichte summieren sich zu 1, weil $n_x^2+n_y^2+n_z^2 = 1$. Das Spiel beschreibt sein Himmelslicht schon in
derselben Form (`skyIrradiance` in `ambient_light.frag`).

**Schritt 7, der Faktor im Bild.** Auf offenem, ebenem Land mit Albedo $\rho_L$ sind die sechs Werte bekannt: von oben
der ganze Himmel, von unten nur das Land, von der Seite je die Hälfte:

$$T^\text{offen}_{+y} = 1,\qquad T^\text{offen}_{-y} = \rho_L,\qquad T^\text{offen}_{\pm x} = T^\text{offen}_{\pm z} = \tfrac12 + \tfrac12\rho_L$$

Der Shader bildet das Verhältnis

$$k(x,n) = \frac{E(x,n)}{E^\text{offen}(n)}$$

und nimmt das Licht von überall damit mal. $k$ ist 1 im Freien und 0 in einer geschlossenen Höhle. Die Helligkeit im
Freien bleibt also die des Spiels; gerechnet ist nur, wie viel davon an einem Ort übrig ist.

**Was die Rechnung nicht enthält.**

- Der Himmel ist nicht gleichmäßig hell. Der Fehler dieser Annahme ist gemessen (Abschnitt „Messung“).
- Sonnenlicht, das in einen Eingang fällt und von dort weiter geworfen wird. Die Sonne zeichnet das Spiel selbst, ihren
  Widerschein nur das Sondengitter.
- Lampen und Feuer. Sie haben eigene Lichter.
- Türen, Tore, Kisten, Figuren: was sich bewegt, wirft hier keinen Schatten. Eine geschlossene Tür lässt Tageslicht
  durch.
- Laub, Zäune und Gitter (Texturen mit Durchsicht) lassen den Himmel ganz durch.

## Ablage

Jeder Messpunkt („Sonde“) hat sechs Werte zu je einem Byte. Gespeichert ist die dritte Wurzel, damit eine Höhle
Schritte von einem Tausendstel des Tageslichts bekommt.

- **Grobes Gitter** über die ganze Welt, eine Sonde alle 16 m (schnelle Stufe: 32 m).
- **Bausteine** aus 8 × 8 × 8 Zellen eines feinen Gitters (2 m, schnelle Stufe 4 m), nur dort, wo eine Fläche in der
  Nähe ist und das feine Gitter etwas anderes sagt als das grobe. In den Welten von Gothic 2 bleibt etwa die Hälfte
  der geprüften Bausteine.
- **Sichtmasken**: für jede Zelle eines Bausteins, welche ihrer acht Ecksonden von der Mitte jedes ihrer acht Achtel aus
  zu sehen sind. Sonden hinter einer Wand zählen dann nicht mit. Ohne das scheint Tageslicht durch dünne Hauswände.
- Sonden im Fels (mehr als 15 % der Strahlen enden auf Rückseiten) zählen nicht.

Beim Zeichnen werden die acht Sonden um einen Bildpunkt gemischt. Gewichtet wird mit dem Abstand, mit der Lage vor der
Fläche und mit der Sichtmaske (`shader/lighting/sky_vis.glsl`, auf der CPU dasselbe in `SkyVis::sample`).

## Zwei Stufen und der Cache

- **Vorgerechnet** mit `SkyVisTool` (Ziel in CMake, `tools/skyvis/main.cpp`): 2 m, 256 oder mehr Strahlen, sechs Würfe.
- **Beim ersten Laden** einer unbekannten oder geänderten Welt: 4 m, 128 Strahlen, drei Würfe, neben dem Spiel auf der
  Hälfte der Kerne. Bis das fertig ist, gilt das alte Verhalten. Danach liegt das Ergebnis im Cache.
- Der Cache liegt im Ordner der Spielstände unter `cache/<welt>.skyvis-<hash>.bin`. Der Hash ist über die Orte aller
  Dreiecke gebildet, die Licht aufhalten. Eine geänderte Welt bekommt also von selbst eine neue Datei.
- `[ENGINE] skyVisDir` nennt einen zweiten Ordner mit vorgerechneten Welten, etwa `~/Games/opengothic/skyvis`. Dort
  wird nach `cache/…` gesucht, wenn im Ordner der Spielstände nichts liegt.
- Im Repository liegen keine gerechneten Daten: sie stammen aus den Welten des Spiels.

```
SkyVisTool --data <Ordner mit .vdf/.mod> [--data …] --world NEWWORLD.ZEN --cache <Ordner>
           [--rays 1024] [--materials] [--stats] [--points 6000] [--path x y z --tsv datei]
```

## Messung

Gemessen am 26. und 27.12.2026 mit `SkyVisTool` auf den vier Welten von Gothic 2 und auf Velaya, 30 Rechenkerne.
Protokolle und Skripte liegen außerhalb des Repositorys unter `~/Games/opengothic/skyvis/` (`final.sh`, `night.sh`,
`logs/`). Kein Mensch hat die Zahlen nachgerechnet.

**Referenz.** Für einen Punkt auf einer Fläche wird $E/E_0$ direkt geschätzt: 16 384 Strahlen (auf den Wegen 65 536),
mit dem Kosinus um die Normale verteilt, sechs Würfe. Gegen eine geschlossene Formel geprüft ist der Strahlverfolger
am Boden eines quadratischen Schachts (4 m breit, 5,7 m tief): Der Anteil des Himmels ist dort der Formfaktor eines
Flächenelements zu einem parallelen Rechteck (Howell, Katalog B-3), und die Rechnung trifft ihn auf 0,002
(`tests/skyvis/main.cpp`).

**Wo gemessen wird.** 6000 Punkte je Welt auf Flächen, die ein Spieler sieht: von Augenhöhe über einem zufälligen
Wegpunkt ein Strahl in zufällige Richtung, der erste Treffer zählt. Verglichen wird $k$ aus dem Gitter mit $k$ aus
der Referenz.

| Welt | Rechenzeit (1024 Strahlen) | Speicher | mittlerer Fehler von $k$ | 95 % der Fehler unter | im Dunkeln ($k<0{,}01$): Gitter / Referenz |
|---|---|---|---|---|---|
| Khorinis (`NEWWORLD`) | 5,3 min | 72 MiB | 0,034 | 0,15 | 0,0063 / 0,0010 |
| Jharkendar (`ADDONWORLD`) | 9,0 min | 47 MiB | 0,029 | 0,12 | 0,0030 / 0,0006 |
| Minental (`OLDWORLD`) | 8,0 min | 42 MiB | 0,037 | 0,13 | 0,0026 / 0,0010 |
| Dracheninsel | 7,7 min | 48 MiB | 0,001 | 0,005 | 0,0008 / 0,0006 |
| Velaya | 5,4 min | 72 MiB | 0,035 | 0,15 | 0,0074 / 0,0009 |

Die Zeiten schwanken, weil nebenher gebaut wurde. Mit 256 Strahlen dauert Velaya 76 s, die schnelle Stufe 21 s.

**Was vom Fehler bleibt.**

- Im Dunkeln liegt der Mittelwert des Gitters über der Referenz, weil an einzelnen Stellen Licht durch eine Wand
  kommt. In Velaya zeigen etwa 1,5 % der dunklen Punkte mehr als 5 % des Tageslichts, wo keines hingehört; 95 % der
  dunklen Punkte liegen unter 0,5 %. Betroffen sind schräg stehende dünne Wände und schräge Decken. Ohne Sichtmasken
  waren es 4,2 %.
- Im Hellen ($k>0{,}5$) ist der mittlere Fehler 0,05. Das ist Struktur unter 2 m: der Fuß einer Mauer, der Boden unter
  einem Tisch.
- Die Annahme des gleichmäßigen Himmels kostet mehr als das Gitter. Gegen einen klaren Himmel nach CIE (Typ 12) weicht
  $k$ an halb offenen Orten im quadratischen Mittel um 0,07 ab, wenn die Sonne 60° hoch steht, und um 0,12 bis 0,25
  bei 20°. Im Dunkeln ist der Unterschied unter 0,003. Ein feineres Gitter lohnt also erst, wenn die Richtung des
  Himmelslichts mitgespeichert wird.

**Abfall vom Eingang nach innen** (Velaya, Boden, Weg entlang des Wegnetzes; Bild und Skript:
`~/Games/opengothic/skyvis/falloff.png`, `falloff.py`):

| Weg nach innen | Höhle im Wald, Referenz | Gitter | Treppenhaus im Leuchtturm, Referenz | Gitter |
|---|---|---|---|---|
| 0 m | 0,31 | 0,31 | 0,37 | 0,33 |
| 2 m | 0,16 | 0,15 | 0,067 | 0,071 |
| 4 m | 0,066 | 0,046 | 0,029 | 0,019 |
| 6 m | 0,022 | 0,012 | 0,012 | 0,008 |
| 8 m | 0,0090 | 0,0036 | 0,0025 | 0,0014 |
| 12 m | 0,0023 | 0,0006 | 0,0001 | 0,0002 |
| 20 m | 0,0006 | 0,0001 | | |

Das Licht fällt hier auf die Hälfte je 1,5 bis 2 m. Ab etwa 6 m liegt das Gitter um den Faktor 2 bis 3 unter der
Referenz; beides ist dort unter 2 % des Tageslichts.

## Abgeleitete Zahlen und was Geschmack bleibt

| Zahl | Wert | Woraus |
|---|---|---|
| Abstand der Sonden | 2 m | Fehler im Dunkeln (Mittel des Gitters bei Referenz 0,0009): 4 m 0,031; 2 m 0,008; 1 m 0,004 bei 235 statt 74 MiB |
| Strahlen je Sonde | 64 (schnell), 256 (vorgerechnet) | quadratischer Fehler 0,0765 / 0,0753 / 0,0743 bei 64 / 256 / 1024: die Strahlen entscheiden wenig |
| Würfe | 6 (schnell 3) | Orte ohne Himmel: zwei Würfe liefern 92 bis 98 % des Lichts, im Minental (heller Stein, Schnee) nur 26 %. Ohne Rückwurf fehlen im Freien 10 % |
| Albedo je Fläche | aus der mittleren Farbe der Textur, mit der Formel des Spiels (`textureAlbedo`) | ersetzt die Annahme 0,25. Land im Mittel: Khorinis und Velaya 0,21, Jharkendar 0,45, Minental 0,36, Dracheninsel 0,13 |
| Bausteine behalten ab | 0,10 Unterschied der dritten Wurzel | halbiert den Speicher (142 → 74 MiB), mittlerer Fehler 0,053 statt 0,050 |
| „geschlossen“ ab (`SkyLightClosed`) | 2 % des Himmels | Khorinis und Velaya: Mittelwert 10 bis 15 m hinter dem Eingang 0,009 bis 0,013. Nach der Belichtungsformel des Spiels liegt eine mittlere Fläche bei 2 % unter etwa 6/255 (gerechnet, nicht am Bild gemessen) |
| Licht in geschlossenen Räumen | $k$ statt eines festen Anteils | Orte ohne Himmel: Mittelwert $10^{-6}$, 99 % unter 0,2 bis 0,6 % (Minental 6 %) |

Keine feste Zahl gibt es für die Reichweite: Das Licht fällt auf die Hälfte je 1,8 m (Khorinis), 1,9 m (Velaya),
3,2 m (Minental) und 10,6 m (Jharkendar, weite Schluchten und Tempel). Die alte Regel mit festen 4 und 9 m passt also
nur zu Khorinis.

**Geschmack bleiben:**

- die Helligkeit im Freien (`scene.ambient` mit seinen Faktoren 0,68 · 0,5 · 2 · 0,3 und der Albedo 0,3, der Anteil
  0,8 des Himmels): die Rechnung liefert nur das Verhältnis zum offenen Land;
- Nachthelligkeit und Mondlicht: Die Stärke des Nachtlichts ist schon an eine Messgröße gebunden (`GMoonIntensity`
  0,36 und `DirectMoonLux` 0,32 entsprechen dem Vollmond von 0,1 bis 0,3 lx). Wie hell die Nacht im Bild wirkt,
  entscheidet die Grenze der Belichtung (höchstens 0,5) und der Regler. Daran ändert das Himmelslicht nichts, es nimmt
  das Nachtlicht nur dort weg, wo der Himmel nicht hinreicht;
- wie stark „Dunkle Höhlen“ das Licht des Sondengitters zurücknimmt;
- die Mindesthelligkeit.

## Belichtung

Die Belichtung folgt dem Licht des offenen Landes (`sky_exposure.comp`), nicht dem, was die Kamera sieht. In einer
Höhle bleibt sie auf dem Wert von draußen. Ein Ort mit 1 % des Himmelslichts erscheint deshalb fast schwarz. Ein Auge
würde sich anpassen.

Eine Anpassung nach dem Himmelsanteil am Ort der Kamera wäre leicht zu bauen, der Wert liegt schon vor (er steuert den
Dunst). Sie würde aber wenig ändern: Lampen und Feuer folgen der Belichtung in diesem Programm nicht, sie sind immer
gleich hell. Heller würde nur der Rest Tageslicht und der Blick aus dem Eingang, der dann überstrahlt. Das ist nicht
gebaut und eine Frage des Geschmacks.

## Was es kostet

- Speicher der Grafikkarte: 42 bis 72 MiB je Welt, solange die Welt geladen ist; dieselbe Menge im Arbeitsspeicher.
- Je Bildpunkt des Lichts von überall: acht Sonden und eine Sichtmaske aus zwei Puffern. Die Zeit je Bild ist nicht
  gemessen.
- Erstes Laden einer unbekannten Welt: etwa 20 s auf 30 Kernen, auf der Hälfte der Kerne neben dem Spiel entsprechend
  länger. Das Laden wartet nicht darauf.
- Platte: 44 bis 76 MB je Welt.

## Grenzen und nicht gemacht

- Im Spiel nicht gesehen. Zu prüfen: Höhleneingang von außen und innen, Haus mit dünner Wand, Nacht, Zeit je Bild,
  ein Dauerlauf mit Weltwechsel.
- Mit dem Sondengitter rechnet dieses weiter selbst, wie viel Himmel ankommt. Das Himmelslicht hier ersetzt dort nur
  die Regel von „Dunkle Höhlen“ und das Nachtblau. Den Himmel ganz aus dem Sondengitter zu nehmen und von hier zu
  liefern, wäre der nächste Schritt.
- Wasser, Schaum, durchsichtige Flächen, Fensterscheiben und Nebel im Raum rechnen ihr Licht von überall wie bisher.
  Nur der Dunst vor der Kamera folgt dem Wert am Ort der Kamera.
- Die älteren Verfahren des indirekten Lichts (1, 2, 4) bekommen den Faktor nicht.
- Gothic 1 und andere Mods als Velaya sind nicht gerechnet.
- Verfeinern im Hintergrund während des Spiels gibt es nicht; die hohe Stufe rechnet nur das Werkzeug.
- Küstenkarte, Dachkarte, Wiesen- und Fensterdaten werden weiter bei jedem Laden neu gebaut. Sie könnten denselben
  Cache nutzen; der Hash der Geometrie und das Schreiben sind dafür da.

## Quellen

Geprüft am 27.12.2026 an der Quelle oder an der Kopie der Autoren, wenn nichts anderes dasteht.

- J. T. Kajiya: The rendering equation. SIGGRAPH ’86, S. 143–150, 1986. doi:10.1145/15922.15902 (nur Titelangaben
  geprüft).
- J. Mitchell, G. McTaggart, C. Green: Shading in Valve’s Source Engine. Kapitel 7 in: Advanced Real-Time Rendering in
  3D Graphics and Games, SIGGRAPH 2006 Course 26. Dort ist der „ambient cube“ beschrieben, Abschnitt 7.4.1.
- J. R. Howell: A Catalog of Radiation Heat Transfer Configuration Factors, Abschnitt B-3.
  https://www.thermalradiation.net/sectionb/B-3.html
- ISO 15469:2004(E) / CIE S 011/E:2003: Spatial distribution of daylight – CIE standard general sky. **Die Norm selbst
  lag nicht vor.** Formel und Parameter des Typs 12 (a = −1, b = −0,32, c = 10, d = −3, e = 0,45) nach E. K. W. Tsang,
  D. H. W. Li, S. Li, Frontiers in Sustainable Cities 4, 2022, doi:10.3389/frsc.2022.792997, Tabelle 1.
- T. Möller, B. Trumbore: Fast, Minimum Storage Ray-Triangle Intersection. Journal of Graphics Tools 2(1), 21–28, 1997.
  doi:10.1080/10867651.1997.10487468 (nur Titelangaben geprüft).
- T. Akenine-Möller: Fast 3D Triangle-Box Overlap Testing. Journal of Graphics Tools 6(1), 29–33, 2001.
  doi:10.1080/10867651.2001.10487535
- I. Wald: On fast Construction of SAH-based Bounding Volume Hierarchies. IEEE Symposium on Interactive Ray Tracing
  2007, 33–40. doi:10.1109/RT.2007.4342588
- M. Jarzynski, M. Olano: Hash Functions for GPU Rendering. Journal of Computer Graphics Techniques 9(3), 20–38, 2020
  (PCG nach M. O’Neill; deren Bericht ist nicht geprüft).
- Z. Majercik, J.-P. Guertin, D. Nowrouzezahrai, M. McGuire: Dynamic Diffuse Global Illumination with Ray-Traced
  Irradiance Fields. Journal of Computer Graphics Techniques 8(2), 1–30, 2019. Das Sondengitter des Spiels folgt
  diesem Verfahren; die Gewichtung nach der Lage vor der Fläche ist von dort.
- Vollmond: C. C. M. Kyba, A. Mohar, T. Posch: How bright is moonlight? Astronomy & Geophysics 58(1), 1.31–1.32, 2017.
  doi:10.1093/astrogeo/atx025 (gemessen 0,26 lx, üblich 0,05 bis 0,1 lx).
- Eine Ablage in Bausteinen mit ungültigen Sonden hat auch Unity („Adaptive Probe Volumes“, Handbuch der HDRP 17).
  Die Sichtmasken je Zellenachtel sind eigene Arbeit; ob es sie anderswo schon gibt, ist nicht recherchiert.
