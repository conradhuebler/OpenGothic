# Normalmaps aus Texturpaketen

Status: 🤖 KI-geschrieben. Von Menschen noch nicht als getestet bestätigt.

Normalmaps sind Zusatzbilder neben den Texturen. Sie sagen dem Licht, wie jeder Bildpunkt geneigt ist, so dass Mauern,
Fels und Boden plastisch wirken. Weder Gothic II, noch Archolos, noch die hier installierten Spine-Mods bringen welche mit
(Stand Dezember 2026). Ohne Dateien ändert sich nichts.

## Einstellungen
- **Normalmaps** (`[PATCHES] normalMaps`, an): wirkt nur, wenn Dateien gefunden wurden.
- **Stärke** (`[PATCHES] normalMapStrength`, 100 %, 0 bis 200).
- Hat eine Fläche eine Normalmap, ersetzt sie dort das *Relief auf Texturen* (`bumpMapping`).

## Dateien und Ordner
- **Name:** `<Texturname>_normal.dds` (oder `.png`), Beispiel `NW_City_Wall_01_normal.dds`. So benennt auch der
  D3D11-Renderer seine Pakete.
- **Grünkanal:** `_normal` ist DirectX-Art (grün wächst im Bild nach unten), `_normal_gl` ist OpenGL-Art.
- **Format:** DDS mit DXT1, DXT3, DXT5 oder BC5 (auch `ATI2`, DX10-Kopf), oder PNG. BC7 wird nicht gelesen.
- **Ordner**, der erste Fund gilt: je `-overlay`-Ordner und dann der Spielordner, darin `Normalmaps/`,
  `system/GD3D11/textures/replacements/Normalmaps_<Name der Mod-INI>/` und `.../Normalmaps_Original/`.
  Unterordner werden mitgelesen. Danach Spielarchive, Mods und `_work`.
- **Varianten:** Fehlt eine Map für `..._C1`, gilt die des Grundnamens ohne `_C1`.
- Das Log nennt je Ordner die Anzahl (`Normal maps: ...`).

## Woher Pakete kommen
Die Maps gehören zu genau einer Textur. Wer die Textur durch ein anderes Paket ersetzt, braucht dessen Maps.
- [GD3D11-Wiki](https://github.com/ataulien/GD3D11/wiki/Home-(EN)): nennt die klassischen Pakete für Gothic II, Vurt und
  L'Hiver auf `gothic-dx11.de`. Die Domain stand im Dezember 2026 zum Verkauf, die Links sind tot. Das Web-Archiv hat
  Kopien von [Vurt (550 MB)](http://web.archive.org/web/20201229204610/http://www.gothic-dx11.de/download/replacements_vurt.zip)
  und L'Hiver (460 MB), vom Grundspiel-Paket keine. Eine Lizenz ist nirgends angegeben: nur privat nutzen, nicht weitergeben.
- [NormalMaps for GII Remaster auf ModDB](https://www.moddb.com/mods/gothic-2-gold-remaster/downloads/normalmaps-for-g2-remaster)
  (etwa 650 MB, passend zu den Texturen jenes Remasters). Nutzungsbedingungen dort prüfen; nicht ausprobiert.

## Technik
- Der Tangentenraum entsteht je Bildpunkt aus den Ableitungen von Position und Texturkoordinate (C. Schüler,
  [Followup: Normal Mapping Without Precomputed Tangents](http://www.thetenthplanet.de/archives/1180), 2013); Meshes
  brauchen keine Tangenten, gespiegelte Koordinaten und animierte Figuren gehen ohne Sonderfall.
- z wird aus x und y berechnet. Der Alphakanal (in den alten Paketen belegt) wird nicht genutzt.
- DDS ohne Mipmaps (so die alten Pakete) und BC5 werden unkomprimiert geladen und brauchen etwa viermal so viel
  Grafikspeicher wie DXT-Dateien mit Mipmaps.
- Nur Flächen mit fester Deckung: Wasser, Teilchen, durchscheinende Flächen und das Inventarbild bleiben wie sie waren.

## Getestet
Skriptgesteuerte Läufe im Testfenster (RTX 5070 Ti, 3440x1384, Gothic II), nicht von einem Menschen gespielt.
Die Testkarten waren aus der Helligkeit der Spieltexturen erzeugt (2504 Stück), also kein fertiges Paket.
- **Sichtbar:** Fels und Mauern bekommen Tiefe; Figur und Schafe ohne Nähte oder Artefakte.
- **Richtung:** Die Bildänderung korreliert an der Felswand mit 0,63 mit dem unabhängig gerechneten *Relief auf
  Texturen*, mit absichtlich falschem Grünkanal nur mit 0,09.
- **Formate:** PNG, `_normal_gl` und BC5 ergeben im Rahmen des Bildrauschens dasselbe Bild.
- **Echte Paketdateien:** 17 Karten des Vurt-Pakets (DXT5 ohne Mipmaps) wurden aus dem GD3D11-Ordner gefunden
  und ohne Fehler geladen; ihre Wirkung im Bild ist nicht geprüft.
- **Kosten:** GPU-Zeit je Bild 2,8 ms ohne Karten, 3,0 ms mit Karten (Materialdurchlauf 0,23 auf 0,36 ms), 60 fps
  gehalten. Grafikspeicher mit unkomprimierten 512er Karten grob 0,4 bis 0,6 GB mehr (ungenau gemessen).

Glanzstellen im Dunkeln (Treppenhaus im Leuchtturm): Streift das Licht einer Lampe eine Fläche nur oder steht es
hinter ihrer Ebene, bekamen die gekippten Huckel von Relief und Normalmaps ein Vielfaches des Lichts der Fläche.
Lampen und Feuer geben ihnen jetzt höchstens das Doppelte dessen, was die glatte Fläche bekäme, und hinter deren Ebene
nichts (`shader/lighting/relief_bound.glsl`); Figuren und ausgeschnittene Flächen bleiben wie vorher. Im Spielfenster
**nicht geprüft**.

Nicht geprüft: Archolos und Spine-Mods, Umschalten im Menü während des Spiels, Grafikkarten ohne Bindless,
Android, ein vollständiges fertiges Paket.
