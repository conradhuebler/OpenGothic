# OpenGothic als AppImage (Linux)

**Stand:** KI-erstellt, nicht von einem Menschen getestet. Am 30.12.2026 von der KI auf dem Baurechner (Manjaro) geprüft (Stand `1ef53e64`):
mit leeren Einstellungen Ordner hinzugefügt, Velaya bis ins Hauptmenü und ein Spielstand geladen. Vom Nutzer am 30.12.2026 auf einem zweiten Rechner
mit integrierter AMD-Grafik gestartet: läuft, erwartungsgemäß langsamer als mit eigener Grafikkarte. Dies ist ein Build des Forks
`conradhuebler/OpenGothic`, keine offizielle OpenGothic-Version.

Eine Datei enthält die Engine (`Gothic2Notr`) und den Modstarter. Spieldaten sind **nicht** enthalten.

## Was gebraucht wird

- Linux auf x86_64 mit glibc 2.38 oder neuer (Ubuntu 24.04, Linux Mint 22, Debian 13, aktuelles Fedora, Arch,
  Manjaro). Ubuntu 22.04 und Debian 12 sind zu alt. Die eigene Version zeigt `ldd --version`.
- Grafikkarte mit Vulkan-Treiber (bei NVIDIA der Treiber des Herstellers). Loader und Treiber kommen vom System,
  in Ubuntu etwa `libvulkan1`.
- FUSE für AppImages (`/dev/fuse`, `fusermount3`). Ohne FUSE: mit `--appimage-extract-and-run` starten.
- X11 oder XWayland für das Spielfenster.
- Eine eigene Installation von Gothic II: Die Nacht des Raben, für Mods zusätzlich deren Ordner.

## Starten

```sh
chmod +x OpenGothic-huebler-fork-*-x86_64.AppImage
./OpenGothic-huebler-fork-*-x86_64.AppImage
```

Es öffnet sich der Modstarter. Unter „Ordner & Engine“ den Ordner der Gothic-Installation hinzufügen, danach eine
Mod oder das Hauptspiel starten. Bedienung und Arbeitsordner: [mods.md](mods.md).

Ohne Fenster:

```sh
./OpenGothic-*.AppImage list
./OpenGothic-*.AppImage start <Schlüssel>
./OpenGothic-*.AppImage engine -g "/Pfad/zu/Gothic II" -window
```

`engine` startet OpenGothic direkt. `Gothic.ini` und Spielstände landen dann im aktuellen Ordner.

## Gut zu wissen

- Die Einstellungen liegen in `~/.config/opengothic/modstarter.json`. Ist dort schon eine andere Engine gewählt,
  etwa eine eingefrorene Kopie von einem früheren Build, benutzt auch das AppImage diese. Der Knopf für die
  mitgelieferte Engine unter „Ordner & Engine“ stellt zurück.
- „Kopie einfrieren“ legt die Engine nach `~/Games/opengothic/stable`. Diese Kopie bleibt auch dann in Gebrauch,
  wenn ein neueres AppImage gestartet wird.
- Lizenzen: im Paket unter `usr/share/licenses` (`--appimage-extract` packt es aus).

## Bauen

```sh
packaging/appimage/in-container.sh      # in einer Ubuntu-24.04-Umgebung, ohne root
```

Das Ergebnis liegt in `~/.cache/opengothic-appimage/out`. Sind die Vulkan-Header des Systems zu alt, mit
`--vulkan-headers <include-Ordner>` neuere angeben. Auf GitHub baut `.github/workflows/appimage.yml` das Paket bei
einem Tag `fork-v*` und hängt es an einen Release-Entwurf. Dieser Ablauf ist noch nie gelaufen.
