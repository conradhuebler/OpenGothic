#!/usr/bin/env python3
"""Start OpenGothic with a mod from a Gothic installation or a Spine mod folder.

  modstarter.py                      window
  modstarter.py list                 show all mods found
  modstarter.py start <key> [args]   start one, extra args go to OpenGothic
  modstarter.py add-game <dir>       add a Gothic installation
  modstarter.py add-spine <dir>      add a Spine "mods" folder
  modstarter.py preset [low|medium|high]
                                     show or set the quality preset
  modstarter.py freeze               play with a copy of the current build, unaffected by later builds
  modstarter.py gaps [key]           what the mods asked for and did not get while playing
  modstarter.py graphics <key>       what other installed mods have for this one (trees, models, textures)
  modstarter.py graphics <key> <source> plants,meshes,textures|off
  modstarter.py graphics <key> override on|off
                                     also replace what the mod has made of its own

The "Gothic" tab holds the settings of the game itself. The starter only writes those that are pinned there
("festlegen"), all others are left to the Gothic.ini and the menu in the game.

The comfort patches (experience bar, sprint, quick loot, ordered quest log, stats on screen) are
rebuilt in the engine; the starter writes their switches into the Gothic.ini of
the working folder. What is changed in the game (options menu, "Mod-Optionen") is taken over from there,
for all mods, only the light belongs to the one mod.

Before every start the savegames that are new are copied to <work folder>/backups.

Every mod gets its own working folder for saves, Gothic.ini and log.txt.

Mods of one's own lie in <work folder>/mods/<name>/ with System/<mod>.ini and _work/Data. They are
listed without any entry in the configuration and laid over the Gothic II installation.
"""
import configparser
import json
import os
import re
import shutil
import subprocess
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path

import gfxpack

PATCHES = {
    "xpBar": "XP-Leiste",
    "sprint": "Dauerhaftes Rennen, auch Begleiter (rechte Umschalttaste halten)",
    "quickLoot": "Quickloot (Taste G), Beute wird links angezeigt",
    "quickLootItems": "Quickloot nimmt auch lose Gegenstände in der Nähe mit",
    "quickLootNoTheft": "Quickloot nimmt nie, was jemandem gehört (Boden und Truhen)",
    "quickLootMouse": "Quickloot auch mit der rechten Maustaste",
    "allView": "Sammelbildschirm: Inventar, Logbuch, Charakter und Handwerk auf einem Bildschirm",
    "allViewPause": "Sammelbildschirm: das Spiel wartet, solange er offen ist",
    "questReady": "Meldung, sobald alle Gegenstände für eine Quest beisammen sind",
    "numberSlots": "Schnellplätze: Gegenstände auf die Zahlentasten (belegte Plätze übernehmen die Taste)",
    "advInventory": "Inventar: Kategorie-Reiter (Q/E oder Klick), Suche (F), eigener Bestand beim Handel",
    "itemPreview": "Inventar: gewählter Gegenstand dreht sich groß im Vordergrund",
    "orderedLog": "Questlog: neue Einträge zuerst und farbig",
    "stats": "Wichtige Werte immer anzeigen: Uhrzeit, Lernpunkte, Erfahrung, Gold, Munition",
    "itemLocator": "Gegenstände in der Nähe markieren (Taste V halten)",
    "itemLocatorLoot": "Markierung auch für Truhen und Leichen mit Beute",
    "ownedHint": "Fremdes Eigentum beim Ansehen rot und mit Hinweis",
    "compass": "Kompass oben rechts",
    "muteSmalltalk": "Kein Geplauder: das Gemurmel der Leute untereinander ist still (Spine-Patch 214)",
    "autosave": "Automatisch speichern (eigene Spielstände, in der Schnellladen-Zeile mit links/rechts)",
    "saveLock": "Speicherverbot der Mods: kein Speichern in Szenen und Kämpfen, in denen der Mod es verbietet",
    "smoothCollision": "An Wänden und Kanten abrollen statt hängenbleiben",
    "freeAimAll": "Freies Zielen mit Bogen und Armbrust (Schulterkamera, Fadenkreuz)",
    "moonPhases": "Mond nimmt zu und ab",
    "noFriendlyFire": "Kein Schaden an Freunden und Begleitern durch den Helden (außer sie greifen an)",
    "pickLockHelper": "Schlossknacken: bisher passende Drehungen anzeigen",
    "generatedMap": "Karten: Welt- und Stadtkarte aus der Welt selbst zeichnen, auf Pergament (aus: die Bilder des Spiels)",
    "speedFreak": "Zeitraffer: Taste Y schaltet dreifache Spielgeschwindigkeit",
    "attackBuffer": "Kampf: ein Schlag, gedrückt beim Taumeln oder Parieren, folgt sofort danach",
    "holdToShoot": "Bogen, Armbrust und Zauber: Pfeil-hoch gehalten schießt weiter",
    "learnPreview": "Lehrer: neuer Wert, Kosten und übrige Lernpunkte bei jeder Wahl und nach dem Lernen",
    "walkToUse": "Komfort: der Held läuft zu Truhe, Bett oder Hebel, statt „zu weit weg“ zu sagen oder hinzuspringen",
    "barterTrade": "Tauschhandel wie in Gothic 1: beide Seiten legen ein Angebot, der Tausch erfolgt erst nach Bestätigung",
    "traderPurse": "Tauschhandel: Händler zahlen nur aus, was in ihrer Kasse ist",
    "dodgeByDistance": "Kampf: Rückwärtssprünge schützen nur, wenn sie aus der Reichweite führen",
    "backParry": "Kampf: Wer mit Schwert oder Axt zurückweicht, pariert",
    "splash": "Kampf: Schwert- und Axthiebe treffen auch die nächsten Gegner davor (ändert die Spielbalance)",
    "bloom": "Grafik: Leuchten heller Flächen (Bloom)",
    "dof": "Grafik: Tiefenschärfe in Dialogen und Zwischensequenzen",
    "dofGameplay": "Grafik: Tiefenschärfe auch beim Spielen",
    "fireDamage": "Feuer brennt (Flammen verletzen den Helden und Kämpfende)",
    "sharpen": "Grafik: Nachschärfen (ohne TAA, FSR und DLSS)",
    "smoothTextures": "Grafik: Texturen aus der Nähe glätten (ohne Klötze, mit feinem Korn)",
    "weather": "Grafik: zufälliges Wetter (bedeckt, Regen, Gewitter, Sturm, Nebel, Aprilwetter)",
    "boatRocking": "Meer: kleine Boote bewegen sich ein wenig mit dem Seegang",
    "clouds3d": "Grafik: 3D-Wolken statt der flachen Wolkendecke (kostet Rechenzeit)",
    "cloudsFromSky": "Grafik: Wolken aus den Himmelsbildern des Spiels geformt (aus: berechnet)",
    "bumpMapping": "Grafik: Relief auf Texturen",
    "normalMaps": "Grafik: Normalmaps aus Texturpaketen (ohne Pakete ohne Wirkung)",
    "waterRipples": "Grafik: Kräuselwellen auf dem Wasser",
    "waterFoam": "Grafik: Schaum am Ufer",
    "openSea": "Grafik: das Meer geht hinter dem Weltrand bis zum Horizont weiter",
    "distantLands": "Grafik: Khorinis, Minental und Jharkendar sind voneinander aus in der Ferne zu sehen",
    "distantLandsBarrier": "Grafik: nahes Nachbarland (L'Hiver) steht selbst da, hinter einer Klippe, und ist nicht betretbar",
    "waterCoast": "Grafik: Meereswellen laufen auf die Küste zu und brechen dort",
    "windAllTrees": "Sturm: auch die sonst unbewegten Bäume und Büsche schwanken",
    "grassBend": "Grafik: Gras und Büsche weichen Figuren aus, die hindurchgehen",
    "waveSwim": "Schwimmen: mit den Wellen schneller, gegen sie langsamer (braucht die Meereswellen)",
    "wetness": "Grafik: Regen macht das Land nass, mit Pfützen (nicht unter Dächern)",
    "hailLayer": "Wetter: Graupel aus Aprilschauern bleibt als dünne weiße Schicht liegen, bis er schmilzt",
    "footprints": "Wetter: Figuren und Tiere hinterlassen Spuren im Graupel",
    "weatherSteps": "Ton: Schritte klingen nach Graupel, Schnee, Pfützen und Matsch",
    "rimBackFaces": "Grafik: dünner Fels zeigt von hinten Fels statt Himmel (wirkt beim Laden)",
    "rimSlopes": "Grafik: Hänge unter offenen Kanten ferner Berge ergänzen (wirkt beim Laden)",
    "fixSmearedTextures": "Grafik: Fels ohne Textur-Streifen (wirkt beim Laden)",
    "realWindows": "Grafik: aufgemalte Fenster wie echte (Zimmer dahinter, Spiegelung, nachts Licht, wo jemand wohnt)",
    "innerWindows": "Grafik: Fenster auch innen, wo nur die Fassade eines hat (braucht Echte Fenster und Raytracing)",
    "smoothAnims": "Figuren: weiche Übergänge zwischen den Animationen",
    "footIk": "Figuren: Füße stehen auf Treppen und Hängen",
    "moveLean": "Figuren: legen sich in Kurven, beim Anlaufen und Bremsen",
    "pathShortcuts": "Figuren: kürzen Ecken ihres Weges ab, wenn der gerade Weg frei ist",
    "skipUnseenWalk": "Figuren: ungesehene Wege abkürzen (wen man nicht sieht, der wird vorgerückt)",
    "lookAtPeople": "Figuren: sehen im Gespräch ihr Gegenüber an",
    "drawInTalk": "Gespräch: Waffen und Zauber ziehen, während geredet wird (nicht bei der Antwortwahl)",
    "followDirect": "Figuren: wer dir folgt, läuft gerade oder auf deiner Spur, wenn der Weg frei ist",
    "cloudShadowExact": "Grafik: Schatten dort, wo die sichtbaren 3D-Wolken stehen (kostet etwas Leistung)",
    "cloudsCoarse": "Grafik: 3D-Wolken mit großen Schritten durch leere Luft (schneller, dünne Schleier schwächer)",
    "cloudsSkipHidden": "Grafik: 3D-Wolken hinter dem Land seltener berechnen (schneller, Himmel leicht anders)",
    "localFog": "Grafik: Sumpfnebel bleibt am Ort (von außen zu sehen, hinaus keine verkürzte Sicht)",
    "initOnLoad": "Laden: Init_Global und Init_<Welt> laufen nach jedem Laden eines Spielstands erneut (aus: nur bei Mods mit Ikarus)",
    "stateLoopSecond": "Figuren: die Zustandsschleife läuft mindestens einmal je Sekunde (aus: einmal je Wahrnehmungszeit)",
    "emptyTriggerIgnored": "Skripte: ein Auslöser ohne Ziel trifft niemanden (aus: alle unbenannten Objekte)",
    "climbOnlyUp": "Figuren: auf dem Weg nur klettern, wenn der Wegpunkt mehr als 1 m höher liegt",
    "carryStuckNpc": "Figuren: wer seinem Wegpunkt 20 s lang nicht näher kommt, wird dorthin versetzt",
}

# Off until switched on
OPTIONAL = {"muteSmalltalk", "distantLandsBarrier", "allView", "questReady", "numberSlots", "generatedMap", "splash", "bloom", "dof", "dofGameplay", "sharpen", "weather", "clouds3d", "bumpMapping", "waveSwim",
            "quickLootMouse", "windAllTrees",
            "smoothCollision", "freeAimAll", "realWindows", "innerWindows", "cloudsSkipHidden", "cloudsCoarse",
            "pathShortcuts", "skipUnseenWalk", "rimBackFaces", "rimSlopes", "fireDamage", "walkToUse", "barterTrade", "traderPurse",
            "localFog"}

# Spine numbers of the patches that bring files for a switch, the first one installed is used
PATCH_FILES = {"sprint": ["330"], "stats": ["361", "625"], "compass": ["357"], "muteSmalltalk": ["214"]}

# Switches the engine reads from another section than [PATCHES]
SECTIONS = {"bumpMapping": "ENGINE", "waterRipples": "ENGINE", "waterFoam": "ENGINE",
            "waterCoast": "ENGINE", "waveSwim": "ENGINE", "invMaxColumns": "GAME", "zCloudShadowScale": "ENGINE"}

# Settings of the patches with their defaults
VALUES = {"diveAngle": 65, "diveByLook": 0, "sprintStrength": 40, "logColor": "FFC040", "questNeeds": 0, "bloomStrength": 30, "dofStrength": 50, "sharpenStrength": 50,
          "normalMapStrength": 100,
          # every so many minutes, alternating over so many files, also after chapters and solved quests
          "speedFreakMultiplier": 3, "splashEnemies": 2, "splashDistance": 300, "meleeReach": 30, "aimSpread": 100,
          "autosaveMinutes": 5, "autosaveSlots": 3, "autosaveEvents": 0,
          # percent of the days
          "weatherOvercast": 25, "weatherRain": 15, "weatherStorm": 5, "weatherFog": 10, "weatherGale": 5, "weatherApril": 10,
          # percent of what the weather and the swell of the day add to the waves of the sea, 0 for none
          "seaStrength": 100,
          "hazeStrength": 100, "sunRays": 100, "sunRayStep": 2, "fogStrength": 100, "fleeceClouds": 0, "cloudSoft": 50, "lowClouds": 100, "groundFog": 100, "drawDistance": 300, "dayLength": 14, "duskLength": 200, "moonLight": 100, "weatherPace": 50, "windStrength": 100,
          # percent of generated grass and flowers on the meadows (0: none), and how far they are seen, meters
          "grassDensity": 0, "flowerDensity": 0, "grassDistance": 40, "grassThinning": 100,
          "wetnessStrength": 100, "steam": 100,
          # percent of the light of candles and lamps, of torches and fires; light every surface gets at least
          "flameLightSmall": 100, "lightReach": 100, "lampsAtNight": 1, "lanternGlow": 1, "campfiresRest": 1, "homeLights": 1, "flameLightLarge": 100, "fireRadius": 0, "npcTorches": 1, "torchInFight": 1, "spellGlow": 1, "mageLight": 1, "sprintLeftShift": 1, "npcPeaceRadius": 10, "npcTorchDawn": 60, "npcTorchDusk": 45, "npcTorchShadowRadius": 15, "npcTorchLightDistance": 8, "heatHaze": 100, "darkSight": 0, "darkCaves": 0, "skyLight": 0, "realFire": 0, "realWindowsMode": 0, "windowRange": 120, "lampShadowRange": 60, "sunShadowRange": 300, "farView": 5, "distantLandsDetail": 1, "distantLandsHaze": 100, "stainedGlass": 100, "minBrightness": 0, "nightBrightness": 100,
          # percent of the usual size, items side by side, percent of the height of the screen
          "interfaceSize": 100, "inventoryScale": 100, "invMaxColumns": 5, "itemPreviewSize": 50,
          # the marks of the things nearby: kind, colors, size and opacity in percent, range in meters
          "locatorStyle": 1, "locatorColors": 1, "locatorSize": 100, "locatorRange": 20, "locatorOpacity": 100}

# The window has the topics of the game menu as tabs, their pages as headings, in the same order and with the same names
GROUPS = {
    "Spielhilfen und Inventar": {
        "Anzeige": ["interfaceSize", "xpBar", "stats", "compass", "orderedLog", "logColor", "questNeeds"],
        "Inventar und Beute": ["quickLoot", "quickLootItems", "quickLootNoTheft", "quickLootMouse", "advInventory",
                               "inventoryScale", "invMaxColumns", "itemPreview", "itemPreviewSize"],
        "Markierungen": ["itemLocator", "itemLocatorLoot", "locatorStyle", "locatorColors", "locatorSize",
                         "locatorRange", "locatorOpacity", "ownedHint"],
        "Sammelbildschirm": ["allView", "allViewPause", "questReady", "numberSlots"],
        "Speichern": ["autosave", "autosaveMinutes", "autosaveSlots", "autosaveEvents", "saveLock"],
        "Komfort": ["speedFreak",
                    "speedFreakMultiplier", "pickLockHelper", "generatedMap", "learnPreview", "walkToUse", "barterTrade",
                    "traderPurse"],
        "Korrekturen": ["initOnLoad", "stateLoopSecond", "emptyTriggerIgnored", "climbOnlyUp", "carryStuckNpc"],
    },
    "Held und Leute": {
        "Bewegung": ["sprint", "sprintLeftShift", "sprintStrength", "smoothCollision", "diveByLook", "smoothAnims",
                     "footIk", "moveLean"],
        "Nahkampf": ["noFriendlyFire", "attackBuffer", "meleeReach", "dodgeByDistance", "backParry", "splash", "splashEnemies",
                     "splashDistance"],
        "Bogen und Armbrust": ["freeAimAll", "aimSpread", "holdToShoot"],
        "Leute": ["muteSmalltalk", "lookAtPeople", "drawInTalk", "followDirect", "pathShortcuts", "skipUnseenWalk", "npcPeaceRadius", "darkSight", "homeLights"],
    },
    "Licht, Feuer und Nacht": {
        "Licht und Dunkelheit": ["nightBrightness", "minBrightness", "darkCaves", "skyLight", "moonPhases",
                                 "moonLight", "dayLength", "duskLength"],
        "Feuer": ["realFire", "flameLightSmall", "flameLightLarge", "campfiresRest", "lampsAtNight", "lightReach",
                  "fireRadius", "fireDamage", "heatHaze"],
        "Fackeln bei Nacht": ["torchInFight", "spellGlow", "npcTorches", "mageLight", "npcTorchDawn", "npcTorchDusk", "npcTorchShadowRadius",
                              "npcTorchLightDistance", "lanternGlow"],
    },
    "Himmel und Wetter": {
        "Dunst und Sonne": ["hazeStrength", "fogStrength", "groundFog", "sunRays", "sunRayStep", "localFog"],
        "Wolken": ["cloudsFromSky", "clouds3d", "cloudShadowExact", "cloudsCoarse", "cloudsSkipHidden", "cloudSoft",
                   "fleeceClouds", "lowClouds"],
        "Wetterhäufigkeit": ["weatherPace", "weather", "weatherOvercast", "weatherRain", "weatherStorm",
                             "weatherGale", "weatherApril", "weatherFog"],
    },
    "Wasser und Wind": {
        "Wasser": ["waterCoast", "waveSwim", "boatRocking", "seaStrength", "waterFoam", "waterRipples", "openSea"],
        "Wind und Nässe": ["windStrength", "windAllTrees", "wetness", "wetnessStrength", "hailLayer", "footprints",
                           "weatherSteps", "steam"],
    },
    "Landschaft": {
        "Ferne Lande": ["distantLands", "distantLandsBarrier", "distantLandsDetail", "farView", "distantLandsHaze"],
        "Wiesen und Pflanzen": ["grassDensity", "flowerDensity", "grassDistance", "grassThinning", "grassBend"],
        "Fenster": ["realWindows", "realWindowsMode", "innerWindows", "windowRange", "stainedGlass"],
        "Relief und Fels": ["bumpMapping", "normalMaps", "normalMapStrength", "rimBackFaces", "rimSlopes", "fixSmearedTextures"],
    },
    "Bild und Leistung": {
        "Bild und Leistung": ["drawDistance", "bloom", "bloomStrength", "dof", "dofGameplay", "dofStrength",
                              "sharpen", "sharpenStrength", "smoothTextures"],
        "Schatten in der Ferne": ["lampShadowRange", "sunShadowRange"],
    },
}

# The names of the options, as in the game menu and the Qt starter
TITLES = {
    "interfaceSize": "Oberflächengröße", "xpBar": "Erfahrungsleiste", "stats": "Werte anzeigen", "compass": "Kompass",
    "itemLocator": "Gegenstände finden", "itemLocatorLoot": "Auch Beute", "ownedHint": "Eigentum zeigen",
    "locatorStyle": "Art der Markierung", "locatorColors": "Farben", "locatorSize": "Größe", "locatorRange": "Reichweite",
    "locatorOpacity": "Deckkraft", "orderedLog": "Questlog sortieren",
    "logColor": "Farbe für Neues", "questNeeds": "Quest-Gegenstände", "quickLoot": "Quickloot", "muteSmalltalk": "Kein Geplauder",
    "quickLootItems": "Auch lose Sachen", "quickLootNoTheft": "Fremdes lassen", "quickLootMouse": "Rechte Maustaste",
    "advInventory": "Inventar-Reiter", "inventoryScale": "Inventargröße", "invMaxColumns": "Inventarspalten",
    "itemPreview": "Großes Bild", "itemPreviewSize": "Größe des Bildes", "allView": "Alles auf einem",
    "allViewPause": "Spiel wartet", "questReady": "Meldung: beisammen", "numberSlots": "Schnellplätze",
    "autosave": "Autom. speichern", "autosaveMinutes": "Zeitabstand", "autosaveSlots": "Spielstände",
    "autosaveEvents": "Auch nach Quests", "saveLock": "Speicherverbot der Mods", "speedFreak": "Zeitraffer", "speedFreakMultiplier": "Tempo",
    "pickLockHelper": "Schlossknack-Hilfe", "generatedMap": "Gezeichnete Karten", "learnPreview": "Lehrer-Vorschau", "walkToUse": "Hinlaufen", "barterTrade": "Tauschhandel", "traderPurse": "Händlerkasse",
    "sprint": "Sprinten", "sprintLeftShift": "Mit links Umschalt", "sprintStrength": "Nötige Stärke",
    "smoothCollision": "An Kanten abrollen", "diveByLook": "Tauchen durch Blick", "smoothAnims": "Weiche Animationen",
    "footIk": "Füße auf dem Boden", "moveLean": "In Kurven legen", "noFriendlyFire": "Freunde schonen",
    "attackBuffer": "Schläge merken", "meleeReach": "Zusätzliche Hiebweite",
    "dodgeByDistance": "Nur Abstand schützt", "backParry": "Rückwärts pariert", "splash": "Rundumhiebe", "splashEnemies": "Weitere Gegner",
    "splashDistance": "Hieb-Reichweite", "freeAimAll": "Freies Zielen", "aimSpread": "Streuung",
    "holdToShoot": "Dauerschuss", "lookAtPeople": "Blickkontakt", "drawInTalk": "Waffe im Gespräch", "followDirect": "Folgen ohne Umwege", "pathShortcuts": "Ecken abkürzen",
    "skipUnseenWalk": "Wege vorspulen", "npcPeaceRadius": "Friedensradius",
    "darkSight": "Verstecken im Dunkeln", "homeLights": "Licht im eigenen Haus", "nightBrightness": "Nachthelligkeit", "minBrightness": "Mindesthelligkeit",
    "darkCaves": "Dunkle Höhlen", "skyLight": "Berechnetes Himmelslicht", "moonPhases": "Mondphasen",
    "moonLight": "Mondlicht", "dayLength": "Tageslänge", "duskLength": "Dauer der Dämmerung",
    "realFire": "Echtes Feuer", "flameLightSmall": "Kerzen und Lampen", "flameLightLarge": "Fackeln und Feuer",
    "campfiresRest": "Lagerfeuer ruhen tags", "lampsAtNight": "Laternen bei Nacht",
    "lightReach": "Reichweite Lampen", "fireRadius": "Feuer nur bei Leuten",
    "fireDamage": "Feuer brennt", "heatHaze": "Hitzeflimmern", "torchInFight": "Fackel im Kampf", "spellGlow": "Licht von Zaubern in der Hand", "mageLight": "Licht der Magier und Paladine",
    "npcTorches": "Fackeln bei Nacht", "npcTorchDawn": "Aus vor Aufgang",
    "npcTorchDusk": "An nach Untergang", "npcTorchShadowRadius": "Fackelschatten",
    "npcTorchLightDistance": "Nicht am Licht", "lanternGlow": "Flammen in Laternen", "hazeStrength": "Dunst in der Ferne",
    "fogStrength": "Nebeldichte", "groundFog": "Bodennebel", "sunRays": "Sonnenstrahlen",
    "sunRayStep": "Strahlenschritt", "localFog": "Nebel bleibt am Ort", "cloudsFromSky": "Spielwolken", "clouds3d": "3D-Wolken",
    "cloudShadowExact": "Genaue Schatten", "cloudsCoarse": "Grobe Schritte",
    "cloudsSkipHidden": "Verdeckte sparen", "cloudSoft": "Weiche Wolken", "fleeceClouds": "Schäfchenwolken",
    "lowClouds": "Tiefe Wolken", "weatherPace": "Wettertempo", "weather": "Zufälliges Wetter",
    "weatherOvercast": "Bedeckte Tage", "weatherRain": "Regentage", "weatherStorm": "Gewittertage",
    "weatherGale": "Sturmtage", "weatherApril": "Apriltage", "weatherFog": "Nebeltage", "waterCoast": "Küstenwellen",
    "waveSwim": "Wellen tragen", "boatRocking": "Boote schaukeln", "seaStrength": "Seegang", "waterFoam": "Schaum", "waterRipples": "Kräuselwellen",
    "openSea": "Offenes Meer", "windStrength": "Windstärke", "windAllTrees": "Alle Bäume im Sturm",
    "wetness": "Nasses Land", "wetnessStrength": "Stärke der Nässe", "hailLayer": "Liegender Graupel",
    "footprints": "Spuren im Graupel", "weatherSteps": "Schritte bei Wetter", "steam": "Dampfendes Land",
    "distantLands": "Ferne Lande", "distantLandsBarrier": "Nachbar als Sperre",
    "distantLandsDetail": "Ferne Lande: Details", "farView": "Fernsicht", "distantLandsHaze": "Ferne Lande: Dunst",
    "grassDensity": "Gras", "flowerDensity": "Blumen", "grassDistance": "Sichtweite des Grases",
    "grassThinning": "Ausdünnung fern", "grassBend": "Gras weicht aus", "realWindows": "Echte Fenster",
    "realWindowsMode": "Fensterart", "innerWindows": "Fenster auch innen", "windowRange": "Sichtweite der Fenster",
    "stainedGlass": "Buntglas",
    "bumpMapping": "Relief auf Texturen", "normalMaps": "Normalmaps", "normalMapStrength": "Relieftiefe",
    "rimBackFaces": "Fels von hinten", "rimSlopes": "Ergänzte Hänge", "fixSmearedTextures": "Keine Textur-Streifen", "drawDistance": "Sichtweite",
    "bloom": "Leuchten (Bloom)", "bloomStrength": "Leuchtstärke", "dof": "Tiefenschärfe",
    "dofGameplay": "Auch beim Spielen", "dofStrength": "Unschärfe", "sharpen": "Nachschärfen",
    "sharpenStrength": "Schärfe", "smoothTextures": "Texturen glätten",
    "lampShadowRange": "Lampenschatten", "sunShadowRange": "Sonnenschatten kleiner Dinge",
    "initOnLoad": "Init beim Laden", "stateLoopSecond": "Zustandsschleife je Sekunde",
    "emptyTriggerIgnored": "Leere Auslöser treffen niemanden", "climbOnlyUp": "Nur bergauf klettern",
    "carryStuckNpc": "Festhängende versetzen",
}

# Shares of the days, together 100 % at most
WEATHER_SHARES = ("weatherOvercast", "weatherRain", "weatherStorm", "weatherFog", "weatherGale", "weatherApril")

# Quality presets as in the mod options of the game, see docs/performance.md: low, medium, high
PRESETS = {
    "drawDistance": (100, 300, 500), "clouds3d": (0, 0, 1), "sunRays": (0, 100, 100), "lowClouds": (0, 100, 100),
    "groundFog": (0, 100, 100), "steam": (0, 100, 100), "giMethod": (0, 0, 3), "zCloudShadowScale": (0, 1, 1), "bloom": (0, 1, 1),
    "sharpen": (0, 1, 1), "heatHaze": (0, 100, 100), "bumpMapping": (0, 1, 1), "normalMaps": (0, 1, 1),
    "stainedGlass": (0, 100, 100), "lampShadowRange": (30, 60, 60), "sunShadowRange": (100, 300, 300),
}
LEVELS = {"low": "Niedrig", "medium": "Mittel", "high": "Hoch"}
# A preset only turns these off or on again, a strength other than 0 is a matter of taste and stays
STRENGTHS = {"sunRays", "lowClouds", "groundFog", "steam", "heatHaze", "stainedGlass"}
# Written only once a preset or the game has set them, the engine picks their default by the graphics card
UNSET = {"zCloudShadowScale": 1}

# Ray traced indirect light (-gi), selectable per mod
LIGHT = {None: "Licht: Standard", 0: "Licht: ohne indirektes Licht", 1: "Licht: Verfahren 1 (nur noch hier gesetzt)",
         2: "Licht: Verfahren 2 (nur noch hier gesetzt)", 3: "Licht: Sondengitter",
         4: "Licht: Verfahren 4 (nur noch hier gesetzt)"}
# The probe grid is the method that is kept up. Another one a mod already has stays listed for it, nobody is switched
LIGHT_OFFERED = (None, 0, 3)
LIGHT_DEFAULTS = {}

# Settings of the game itself, as far as OpenGothic reads them: (section, key, title, choices, default, own, help).
# choices: None for an on/off switch, pairs of value and name, "percent" for 0 to 1, or a range with a unit.
# own: the engine writes its default into the Gothic.ini of the working folder, the one of the game does not count.
# Nothing of them is written unless it has been set here
ORIGINAL = {
    "Spiel": [
        ("GAME", "subTitles", "Untertitel", None, "1", False, "Gesprochenes als Text einblenden."),
        ("GAME", "subTitlesPlayer", "Untertitel des Helden", None, "1", False, "Auch was der Held sagt."),
        ("GAME", "animatedWindows", "Animierte Fenster", None, "1", False, "Gesprächsfenster fahren ein und aus."),
        ("GAME", "highlightMeleeFocus", "Kampf-Fokus", [("0", "kein"), ("1", "Quadrat")], "0", False,
         "Rahmen um den anvisierten Gegner."),
        ("GAME", "useGothic1Controls", "Gothic-1-Steuerung", None, "0", True, "Alte Steuerung im Kampf."),
        ("GAME", "camLookaroundInverse", "Umschau umkehren", None, "0", False, "Kamera senkrecht umgekehrt."),
        ("GAME", "enableMouse", "Maus", None, "1", True, "Maussteuerung."),
        ("GAME", "mouseSensitivity", "Maus Empfindlichk.", "percent", "0.5", False, "Wie weit die Maus dreht."),
        ("GAME", "useQuickSaveKeys", "Tasten zum Schnellspeichern", None, "1", True, "Schnellspeichern und Schnellladen."),
        ("GAME", "usePotionKeys", "Tasten für Tränke", None, "1", False, "Heiltrank und Manatrank auf eigener Taste."),
    ],
    "Grafik": [
        ("ENGINE", "zWindEnabled", "Objekt Wind", None, "0", False, "Bäume und Büsche bewegen sich im Wind."),
        ("ENGINE", "zEnvMappingEnabled", "Glanzeffekte", None, "1", False, "Spiegelungen auf Wasser und Nässe."),
        ("RENDERER_D3D", "zFogRadial", "Radialnebel", None, "1", False, "Nebel mit Schatten und Sonnenstrahlen."),
    ],
    "Video": [
        ("INTERNAL", "vidResIndex", "Auflösung", [("0", "100 %"), ("1", "75 %"), ("2", "50 %")], "0", True,
         "Auflösung, in der die Welt berechnet wird."),
        ("ENGINE", "zMaxFPS", "Bildrate begrenzen", (0, 240, " FPS"), "0", False,
         "0: keine Grenze. FPS_Limit in der SystemPack.ini geht vor."),
        ("VIDEO", "zVidBrightness", "Helligkeit", "percent", "0.5", False, "50 % ist unverändert."),
        ("VIDEO", "zVidContrast", "Kontrast", "percent", "0.5", False, "50 % ist unverändert."),
        ("VIDEO", "zVidGamma", "Gamma", "percent", "0.5", False, "50 % ist unverändert."),
        ("GAME", "scaleVideos", "Videos", [("1", "an"), ("-1", "aus")], "1", False, "Filme des Spiels abspielen."),
    ],
    "Audio": [
        ("SOUND", "soundEnabled", "Soundeffekte und Sprache", None, "1", False, ""),
        ("SOUND", "soundVolume", "Sound-Lautst.", "percent", "0.5", False, "Soundeffekte und Sprachausgabe."),
        ("SOUND", "musicEnabled", "Musik", None, "1", False, "Hintergrundmusik."),
        ("SOUND", "musicVolume", "Musik-Lautst.", "percent", "0.5", False, ""),
        ("INTERNAL", "soundProviderIndex", "Soundprovider", [("0", "OpenGothic"), ("1", "GothicKit")], "1", True,
         "Womit die Musik gespielt wird."),
    ],
}


def original_value(cfg, mod, option):
    """What is in effect for a mod, and whether the starter holds it there."""
    section, key, _, _, default, own, _ = option
    pinned = cfg.get("gothic", {}).get(f"{section}.{key}")
    if pinned is not None:
        return pinned, True
    if mod:
        system = child(mod.game, "system", "Gothic.ini")
        for path in [Path(cfg["workdir"]) / mod.key / "Gothic.ini", None if own else system]:
            ini = read_ini(path) if path and path.is_file() else None
            text = ini.get(section, key, fallback=None) if ini else None
            text = text.split(";")[0].strip() if text else ""
            if text:
                return text, False
    return default, False


def pin(cfg, name, value):
    """Hold a setting of the game at a value for every start, None lets it go."""
    pins = cfg.setdefault("gothic", {})
    if value is None:
        pins.pop(name, None)
    else:
        pins[name] = value
    if not pins:
        del cfg["gothic"]


def pinned_settings(cfg):
    pins = cfg.get("gothic", {})
    return {(s, k): pins[f"{s}.{k}"] for group in ORIGINAL.values() for s, k, *_ in group if f"{s}.{k}" in pins}


# What the starter wrote into the Gothic.ini of a working folder: whatever differs later was changed in the game
WRITTEN = "modstarter-written.json"

CONFIG = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config")) / "opengothic" / "modstarter.json"


@dataclass
class Mod:
    key: str
    title: str
    version: str
    game: Path
    ini: str = ""
    overlay: Path | None = None
    under: tuple = ()  # further copies of the Spine folder that fill the gaps of the overlay, lowest first
    forced: dict = field(default_factory=dict)  # [OPENGOTHIC_FORCE] of the ini, keys in lower case
    local: bool = False  # a mod from <work folder>/mods


def load_config():
    cfg = {
        "binary": str(Path(__file__).resolve().parent.parent / "build" / "opengothic" / "Gothic2Notr"),
        "workdir": str(Path.home() / "Games" / "opengothic"),
        "games": [],
        "spine": [],
        "patches": {name: name not in OPTIONAL for name in PATCHES},
        "values": dict(VALUES),
        "light": {},
    }
    if CONFIG.exists():
        for key, value in json.loads(CONFIG.read_text()).items():
            # switches added later keep their default in a saved configuration
            cfg[key] = cfg[key] | value if isinstance(cfg.get(key), dict) else value
    return cfg


def save_config(cfg):
    CONFIG.parent.mkdir(parents=True, exist_ok=True)
    CONFIG.write_text(json.dumps(cfg, indent=2) + "\n")


def child(folder, *names):
    """Case-insensitive path lookup, the mods come from Windows."""
    path = Path(folder)
    for name in names:
        if not path.is_dir():
            return None
        path = next((p for p in path.iterdir() if p.name.lower() == name.lower()), None)
        if path is None:
            return None
    return path


def read_ini(path):
    ini = configparser.ConfigParser(strict=False, interpolation=None, allow_no_value=True)
    text = path.read_text(encoding="cp1252", errors="replace")
    # some mods write about themselves above the first section
    start = re.search(r"(?m)^[ \t]*\[", text)
    try:
        ini.read_string(text[start.start():] if start else text)
    except configparser.Error:
        return None
    return ini


def archives(root):
    data = child(root, "Data")
    return {p.name.lower() for p in data.rglob("*") if p.suffix.lower() == ".mod"} if data else set()


def mod_inis(root):
    """Mod descriptions below <root>/System whose archives are present."""
    system = child(root, "System")
    if system is None:
        return
    present = archives(root)
    for path in sorted(system.iterdir()):
        if path.suffix.lower() != ".ini":
            continue
        ini = read_ini(path)
        if ini is None or not ini.has_option("FILES", "VDF"):
            continue
        wanted = (ini.get("FILES", "VDF") or "").lower().split()
        if not wanted or not present.intersection(wanted):
            continue
        yield path, ini


def spine_mods(spines):
    """Descriptions and folders of the Spine mods: number, ini path, ini, folders with the most important one last.

    Spine may keep two copies of a mod, mods/<id> and mods/mods/<id>. The newer one wins, but it holds only what an
    update has changed: files that are missing there, an archive or the ini, come from the other one."""
    copies = {}
    for spine in map(Path, spines):
        for folder in [*spine.glob("*"), *spine.glob("mods/*")]:
            if folder.name.isdigit() and folder.is_dir():
                present = archives(folder)
                stamp = max((p.stat().st_mtime for p in folder.rglob("*") if p.suffix.lower() == ".mod"), default=0)
                copies.setdefault(folder.name, []).append((stamp, folder, present))
    for number, found in sorted(copies.items(), key=lambda i: int(i[0])):
        found.sort(key=lambda i: i[0], reverse=True)
        done = set()
        for _, home, _ in found:
            system = child(home, "System")
            for path in sorted(system.iterdir()) if system else []:
                if path.suffix.lower() != ".ini" or path.name.lower() in done:
                    continue
                ini = read_ini(path)
                if ini is None or not ini.has_option("FILES", "VDF"):
                    continue
                wanted = (ini.get("FILES", "VDF") or "").lower().split()
                sources = [next((f for _, f, present in found if name in present), None) for name in wanted]
                if not any(sources):
                    continue
                done.add(path.name.lower())
                yield number, path, ini, [f for _, f, _ in reversed(found) if f in sources or f == home]


def local_mods(folder):
    """Mods of one's own: ini path, ini and folder, for every <folder>/<name> with System/*.ini and _work/Data."""
    root = Path(folder)
    for home in sorted(root.iterdir()) if root.is_dir() else []:
        work = child(home, "_work", "Data")
        system = child(home, "System")
        if work is None or not work.is_dir() or system is None:
            continue
        for path in sorted(system.iterdir()):
            if path.suffix.lower() != ".ini" or not path.is_file():
                continue
            ini = read_ini(path)
            # a mod description, not a Gothic.ini or the like
            if ini is None or not (ini.has_section("FILES") or ini.has_section("SETTINGS")):
                continue
            yield path, ini, home


def slug(text):
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


def info(ini, path, option, fallback):
    return (ini.get("INFO", option, fallback=None) or fallback).strip()


def packed_archolos():
    """Installations of the Archolos release that is a game of its own, in the usual Wine folders of GOG games."""
    home = Path.home() / "Games"
    return sorted({p.parent.parent for depth in ("*", "*/*")
                   for p in home.glob(f"{depth}/drive_c/GOG Games/*/Data/KM_Worlds.mod")
                   if is_packed_archolos(p.parent.parent)})


def is_packed_archolos(game):
    """The release of 2026 has neither the ini nor a _work folder, OpenGothic finds its archives and world itself."""
    return bool(child(game, "Data", "KM_Worlds.mod")) and not child(game, "System", "TheChroniclesOfMyrtana.ini")


def forced_of(ini):
    """The switches a mod holds while it runs."""
    if not ini.has_section("OPENGOTHIC_FORCE"):
        return {}
    return {k: (v or "").split(";")[0].strip() for k, v in ini.items("OPENGOTHIC_FORCE")}


def find_mods(cfg):
    mods = {}
    base = None
    games = [Path(game) for game in cfg["games"]]
    games += [game for game in packed_archolos() if game not in games]
    for game in games:
        if child(game, "Data") is None:
            continue
        if is_packed_archolos(game):
            # own key, its saves do not fit the older release
            mods.setdefault("archolos-ii", Mod("archolos-ii", "The Chronicles of Myrtana: Archolos – Mod of the Decade",
                                               "2.0", game))
            continue
        own = list(mod_inis(game))
        if child(game, "System", "TheChroniclesOfMyrtana.ini"):
            mods["archolos"] = Mod("archolos", "The Chronicles of Myrtana: Archolos", "", game,
                                   "TheChroniclesOfMyrtana.ini")
            continue
        base = base or game
        key = slug(game.name)
        mods[key] = Mod(key, game.name, "", game)
        for path, ini in own:
            key = slug(path.stem)
            mods[key] = Mod(key, info(ini, path, "Title", path.stem), info(ini, path, "Version", ""), game, path.name,
                            forced=forced_of(ini))

    if base is None:
        return list(mods.values())
    for number, path, ini, folders in spine_mods(cfg["spine"]):
        key = slug(path.stem)
        if key in mods:
            key = f"{key}-{number}"
        mods[key] = Mod(key, info(ini, path, "Title", path.stem), info(ini, path, "Version", ""), base,
                        path.name, folders[-1], tuple(folders[:-1]), forced_of(ini))
    for path, ini, home in local_mods(Path(cfg["workdir"]) / "mods"):
        key = slug(path.stem)
        # "mods" holds these folders and "stable" the frozen engine, neither is a working folder of a mod
        if key in mods or key in ("mods", "stable"):
            key = f"{key}-{slug(home.name)}"
        mods[key] = Mod(key, info(ini, path, "Title", path.stem), info(ini, path, "Version", ""), base,
                        path.name, home, forced=forced_of(ini), local=True)
    return list(mods.values())


def write_section(path, section, values):
    """Set keys of one ini section, everything else stays as the game wrote it."""
    lines = path.read_text(errors="surrogateescape").splitlines() if path.exists() else []
    header = f"[{section}]"
    first = next((i for i, line in enumerate(lines) if line.strip().lower() == header.lower()), None)
    if first is None:
        first = len(lines)
        lines.append(header)
    end = next((i for i in range(first + 1, len(lines)) if lines[i].lstrip().startswith("[")), len(lines))
    kept = [line for line in lines[first + 1:end] if line.strip() and line.split("=")[0].strip() not in values]
    lines[first + 1:end] = [f"{key}={value}" for key, value in values.items()] + kept
    path.write_text("\n".join(lines) + "\n", errors="surrogateescape")


def patch_folders(cfg, mod):
    """Spine patches whose files the engine uses: animations and pictures."""
    found = []
    for switch, numbers in PATCH_FILES.items():
        if mod.forced.get(switch.lower(), str(int(bool(cfg["patches"].get(switch))))) != "0":
            # Spine keeps a patch in mods/<id> or in mods/mods/<id>
            folders = (Path(spine) / sub / number for number in numbers for spine in cfg["spine"] for sub in ("", "mods"))
            found += [next((f for f in folders if child(f, "Data")), None)]
    return [f for f in found if f]


def light_of(cfg, mod):
    # "*" is what a preset chose for every mod without a choice of its own
    return cfg["light"].get(mod.key, cfg["light"].get("*", LIGHT_DEFAULTS.get(mod.key)))


def apply_preset(cfg, level):
    for key, wanted in PRESETS.items():
        value = wanted[list(LEVELS).index(level)]
        if key == "giMethod":
            cfg["light"] = {"*": value}
        elif key in PATCHES:
            cfg["patches"][key] = bool(value)
        elif not (key in STRENGTHS and value and cfg["values"].get(key)):
            cfg["values"][key] = value


def preset_of(cfg):
    """The preset the settings match, or None."""
    for index, level in enumerate(LEVELS):
        def matches(key, value):
            if key == "giMethod":
                # without any choice of a light there is nothing that differs
                return all(light == value for light in cfg["light"].values())
            if key in PATCHES:
                return bool(cfg["patches"].get(key)) == bool(value)
            found = cfg["values"].get(key, UNSET.get(key, 0))
            return bool(found) == bool(value) if key in STRENGTHS else found == value
        if all(matches(key, wanted[index]) for key, wanted in PRESETS.items()):
            return level
    return None


def ini_settings(cfg, mod):
    """All settings of a mod as (section, key) -> value."""
    switches = {name: int(bool(cfg["patches"].get(name))) for name in PATCHES}
    light = light_of(cfg, mod)
    return ({(SECTIONS.get(name, "PATCHES"), name): value for name, value in switches.items()}
            | {(SECTIONS.get(name, "PATCHES"), name): value for name, value in {**VALUES, **cfg["values"]}.items()}
            | {("ENGINE", "giMethod"): -1 if light is None else light})


def write_settings(work, settings, pinned):
    """pinned: settings of the game, they are not taken over from it, so they are not noted as written."""
    both = settings | pinned
    for section in sorted({section for section, _ in both}, reverse=True):
        write_section(work / "Gothic.ini", section, {k: v for (s, k), v in both.items() if s == section})
    (work / WRITTEN).write_text(json.dumps({f"{s}.{k}": v for (s, k), v in settings.items()}, indent=2) + "\n")


def number(text):
    """The game writes 1 and 1.000000 for the same number; None for other texts."""
    try:
        value = float(text)
        return int(value) if value.is_integer() else value
    except (ValueError, OverflowError):
        return None


def adopt_settings(cfg):
    """Take over what was changed in the game since the last start, the latest change wins."""
    folders = [p.parent for p in Path(cfg["workdir"]).glob(f"*/{WRITTEN}") if (p.parent / "Gothic.ini").is_file()]
    changed = False
    for work in sorted(folders, key=lambda f: (f / "Gothic.ini").stat().st_mtime):
        ini = read_ini(work / "Gothic.ini")
        try:
            written = json.loads((work / WRITTEN).read_text())
        except ValueError:
            continue
        found = {}
        if ini and ini.has_option("ENGINE", "zCloudShadowScale"):
            written.setdefault("ENGINE.zCloudShadowScale", None)
        for name, old in written.items():
            section, key = name.split(".", 1)
            text = ini.get(section, key, fallback=None) if ini else None
            if text is None:
                continue
            value = number(text)
            if value is None or key == "logColor":
                value = text.strip()
            if str(value).lower() != str(old).lower():
                found[name] = value
        for name, value in found.items():
            key = name.split(".", 1)[1]
            if key == "giMethod":
                cfg["light"][work.name] = value if value in LIGHT else None
            elif key in PATCHES:
                cfg["patches"][key] = bool(value)
            else:
                cfg["values"][key] = value
        if found:
            save_config(cfg)
            (work / WRITTEN).write_text(json.dumps(written | found, indent=2) + "\n")
            changed = True
    return changed


def backup_saves(work, keep=30):
    """A copy of every state of every savegame, the newest ones are kept."""
    store = work / "backups"
    for save in work.glob("save_*.sav"):
        stamp = time.strftime("%Y%m%d-%H%M%S", time.localtime(save.stat().st_mtime))
        copy = store / f"{stamp}_{save.name}"
        if not copy.exists():
            store.mkdir(exist_ok=True)
            shutil.copy2(save, copy)
    for old in sorted(store.glob("*.sav"))[:-keep]:
        old.unlink()


def edit_folder(cfg, mod):
    """Where the level editor writes for a mod (docs/welteditor.md), never into the game or the mod."""
    return Path(cfg["workdir"]) / "welteditor" / mod.key / "overlay"


def has_edits(cfg, mod):
    return (edit_folder(cfg, mod) / "Data" / "welteditor.vdf").is_file()


def plays_edits(cfg, mod):
    """On unless switched off; counts once something was saved with the editor."""
    return bool(cfg.get("edits", {}).get(mod.key, True))


def set_edits(cfg, mod, on):
    edits = cfg.setdefault("edits", {})
    # on is the default and leaves no entry, as in the starter with the window
    if on:
        edits.pop(mod.key, None)
    else:
        edits[mod.key] = False
    if not edits:
        cfg.pop("edits")
    save_config(cfg)


def editor_binary(cfg):
    """The level editor that belongs to the engine: beside it, else the build of the repository."""
    if os.environ.get("OPENGOTHIC_SPACER"):
        return Path(os.environ["OPENGOTHIC_SPACER"])
    beside = Path(cfg["binary"]).parent / "Spacer"
    if beside.is_file():
        return beside
    return Path(__file__).resolve().parent.parent / "build" / "opengothic" / "Spacer"


def freeze(cfg):
    """Copy the build of the repository aside and let the starter use the copy."""
    source = Path(__file__).resolve().parent.parent
    built = source / "build" / "opengothic" / "Gothic2Notr"
    stable = Path(cfg["workdir"]) / "stable"
    stable.mkdir(parents=True, exist_ok=True)
    target = stable / "Gothic2Notr"
    if target.exists():
        os.replace(target, stable / "Gothic2Notr.previous")
    shutil.copy2(built, target)
    # the level editor and the files of the far lands belong to this build and go with it
    if (built.parent / "Spacer").is_file():
        shutil.copy2(built.parent / "Spacer", stable / "Spacer.new")
        os.replace(stable / "Spacer.new", stable / "Spacer")
    lands = sorted((source / "scripts" / "farlands").glob("*.farlands"))
    if lands:
        (stable / "farlands").mkdir(exist_ok=True)
        for old in (stable / "farlands").glob("*.farlands"):
            old.unlink()
        for file in lands:
            shutil.copy2(file, stable / "farlands" / file.name)
    commit = subprocess.run(["git", "-C", str(source), "log", "-1", "--format=%h %s"],
                            capture_output=True, text=True).stdout.strip()
    (stable / "VERSION").write_text(commit + "\n")
    cfg["binary"] = str(target)
    save_config(cfg)
    return commit


def graphics_of(cfg, mod):
    return cfg.get("graphics", {}).get(mod.key, {})


def choose_graphics(cfg, mod, source, categories):
    """Take these categories of another mod, none to take nothing."""
    choice = cfg.setdefault("graphics", {}).setdefault(mod.key, {})
    chosen = choice.setdefault("from", {})
    chosen.pop(source, None)
    if categories:
        chosen[source] = [c for c in gfxpack.CATEGORIES if c in categories]
    save_config(cfg)


def override_graphics(cfg, mod, on):
    cfg.setdefault("graphics", {}).setdefault(mod.key, {})["override"] = bool(on)
    save_config(cfg)


def shader_cache(cfg):
    """The environment with a shader cache folder of the game's own: the one the NVIDIA driver keeps by itself has no
    effect for it, so that the first picture after every start took 7 to 14 s (docs/loading.md)."""
    env = dict(os.environ)
    folder = Path(cfg["workdir"]) / "shadercache"
    if "__GL_SHADER_DISK_CACHE_PATH" not in env:
        folder.mkdir(parents=True, exist_ok=True)
        env["__GL_SHADER_DISK_CACHE_PATH"] = str(folder)
    return env


def start(cfg, mod, extra=()):
    binary = Path(cfg["binary"])
    if not binary.is_file():
        raise FileNotFoundError(f"OpenGothic not found: {binary} (set \"binary\" in {CONFIG})")
    work = Path(cfg["workdir"]) / mod.key
    work.mkdir(parents=True, exist_ok=True)
    backup_saves(work)
    adopt_settings(cfg)
    write_settings(work, ini_settings(cfg, mod), pinned_settings(cfg))
    args = [str(binary), "-g", str(mod.game)]
    if gfxpack.prepare(work / "gfxpack", mod, find_mods(cfg), graphics_of(cfg, mod)):
        args += ["-overlay", str(work / "gfxpack")]
    # the last overlay wins, so the mod comes after the patches
    for folder in patch_folders(cfg, mod):
        args += ["-overlay", str(folder)]
    for folder in [*mod.under, *([mod.overlay] if mod.overlay else [])]:
        args += ["-overlay", str(folder)]
    # what the level editor changed goes on top
    if plays_edits(cfg, mod) and has_edits(cfg, mod):
        args += ["-overlay", str(edit_folder(cfg, mod))]
    if mod.ini:
        args.append(f"-game:{mod.ini}")
    args += extra
    with open(work / "console.log", "wb") as log:
        return subprocess.Popen(args, cwd=work, stdout=log, stderr=subprocess.STDOUT, env=shader_cache(cfg))


def gap_report(cfg, key=None):
    """Summary of the gaps.tsv files the engine writes into the working folders."""
    lines = []
    for work in sorted(Path(cfg["workdir"]).iterdir() if Path(cfg["workdir"]).is_dir() else []):
        source = work / "gaps.tsv"
        if (key and work.name != key) or not source.is_file():
            continue
        kinds = {}
        for row in source.read_text(errors="replace").splitlines():
            fields = row.split("\t")
            if len(fields) >= 3 and fields[2].isdigit():
                kinds.setdefault(fields[0], []).append((int(fields[2]), fields[1], (fields + [""])[3]))
        lines.append(f"=== {work.name}")
        for kind, entries in sorted(kinds.items()):
            lines.append(f"  {kind}: {len(entries)} verschiedene")
            for count, what, where in sorted(entries, reverse=True)[:15]:
                lines.append(f"    {count:>8}x  {what}" + (f"   <- {where}" if where else ""))
    return "\n".join(lines) or "Noch nichts aufgezeichnet: erst eine Mod spielen."


def window(cfg):
    from PySide6 import QtCore, QtGui, QtWidgets

    app = QtWidgets.QApplication(sys.argv)
    win = QtWidgets.QWidget()
    win.setWindowTitle("OpenGothic Modstarter")
    win.resize(900, 700)
    layout = QtWidgets.QVBoxLayout(win)
    table = QtWidgets.QTreeWidget()
    table.setHeaderLabels(["Mod", "Version", "Quelle"])
    table.setRootIsDecorated(False)
    layout.addWidget(table)
    options = QtWidgets.QHBoxLayout()
    in_window = QtWidgets.QCheckBox("Im Fenster")
    marvin = QtWidgets.QCheckBox("Marvin-Modus (Konsole)")
    with_edits = QtWidgets.QCheckBox("Mit den Bearbeitungen spielen")
    with_edits.setToolTip("Was der Welteditor für diese Mod gespeichert hat. Aus: wie die Mod es mitbringt.")
    options.addWidget(in_window)
    options.addWidget(marvin)
    options.addWidget(with_edits)
    options.addStretch()
    options.addWidget(QtWidgets.QLabel("Qualität:"))
    quality = QtWidgets.QComboBox()
    quality.addItem("Eigene", None)
    for level, text in LEVELS.items():
        quality.addItem(text, level)
    quality.setToolTip("Stellt alles, was Leistung kostet, auf einmal ein; danach einzeln änderbar.")
    options.addWidget(quality)
    graphics = QtWidgets.QPushButton("Grafik aus anderen Mods …")
    graphics.setToolTip("Bäume, Modelle und Texturen einer anderen installierten Mod in dieser verwenden")
    options.addWidget(graphics)
    light = QtWidgets.QComboBox()
    for value in LIGHT_OFFERED:
        light.addItem(LIGHT[value], value)
    options.addWidget(light)
    layout.addLayout(options)
    held = QtWidgets.QLabel()
    held.setWordWrap(True)
    held.hide()
    layout.addWidget(held)
    tabs = QtWidgets.QTabWidget()
    boxes = {}
    values = {}  # switches that are kept with the numbers
    numbers = {}

    def show_preset():
        quality.setCurrentIndex(quality.findData(preset_of(cfg)) if preset_of(cfg) else 0)

    def save():
        save_config(cfg)
        show_preset()

    # range, step and unit of the numbers; a text here explains the values
    spins = {"sprintStrength": ("Stärke zum Rennen:", 0, 500, 1, ""),
             "darkSight": ("Verstecken im Dunkeln (0: wie im Spiel):", 0, 100, 25, " %"),
             "grassDensity": ("Gras und Brennnesseln (0: aus):", 0, 200, 25, " %"),
             "flowerDensity": ("Blumen und Johanniskraut (0: aus):", 0, 200, 25, " %"),
             "grassDistance": ("Sichtweite von Gras und Blumen:", 20, 100, 10, " m"),
             "grassThinning": ("Ausdünnung in der Ferne (100: üblich, 0: keine):", 0, 300, 25, " %"),
             "seaStrength": ("Seegang durch Wetter und Dünung:", 0, 300, 1, " %"),
             "interfaceSize": ("Oberflächengröße:", 70, 250, 10, " %"),
             "inventoryScale": ("Inventargröße:", 70, 200, 10, " %"),
             "invMaxColumns": ("Inventarspalten:", 3, 15, 1, ""),
             "itemPreviewSize": ("Großes Bild, Anteil der Höhe:", 20, 90, 5, " %"),
             "questNeeds": ("Quest-Gegenstände (0 aus, 1 nur Erwähntes, 2 alles):", 0, 2, 1, ""),
             "locatorStyle": ("Markierung (0 Punkt, 1 Name, 2 Rahmen, 3 Kugel):", 0, 3, 1, ""),
             "locatorColors": ("Farben (0 nach Art, 1 nach Besitz):", 0, 1, 1, ""),
             "locatorSize": ("", 50, 300, 25, " %"),
             "locatorRange": ("", 5, 60, 5, " m"),
             "locatorOpacity": ("", 20, 100, 10, " %"),
             "realFire": ("Echtes Feuer (0 Original, 1 Volumen, 2 mit Strömung):", 0, 2, 1, ""),
             "realWindowsMode": ("Echte Fenster, Art (0 gerechnet, 1 Loch mit Scheibe):", 0, 1, 1, ""),
             "farView": ("Fernsicht (0 aus, 1 bis 4: 1/2/4/8 km, 5 alles):", 0, 5, 1, ""),
             "distantLandsDetail": ("Ferne Lande, Details (0 niedrig, 1 hoch):", 0, 1, 1, ""),
             "distantLandsHaze": ("Ferne Lande, Dunst:", 0, 200, 10, " %"),
             "autosaveMinutes": ("", 1, 60, 1, " min"),
             "autosaveSlots": ("", 1, 10, 1, ""),
             "speedFreakMultiplier": ("", 2, 10, 1, "-fach"),
             "meleeReach": ("", 0, 80, 10, " cm"),
             "splashEnemies": ("", 1, 10, 1, ""),
             "splashDistance": ("", 100, 600, 50, " cm"),
             "aimSpread": ("", 0, 300, 10, " %"),
             "npcPeaceRadius": ("", 0, 50, 1, " m"),
             "nightBrightness": ("", 0, 200, 10, " %"),
             "minBrightness": ("", 0, 100, 5, " %"),
             "darkCaves": ("", 0, 100, 5, " %"),
             "moonLight": ("", 0, 200, 10, " %"),
             "dayLength": ("", 8, 16, 1, " h"),
             "duskLength": ("", 100, 300, 25, " %"),
             "flameLightSmall": ("", 0, 300, 10, " %"),
             "flameLightLarge": ("", 0, 300, 10, " %"),
             "lightReach": ("", 50, 200, 10, " %"),
             "fireRadius": ("", 0, 100, 1, " m"),
             "heatHaze": ("", 0, 200, 10, " %"),
             "npcTorchDawn": ("", 0, 180, 1, " min"),
             "npcTorchDusk": ("", 0, 120, 1, " min"),
             "npcTorchShadowRadius": ("", 0, 60, 1, " m"),
             "npcTorchLightDistance": ("", 0, 30, 1, " m"),
             "hazeStrength": ("", 0, 200, 10, " %"),
             "fogStrength": ("", 0, 200, 10, " %"),
             "groundFog": ("", 0, 200, 10, " %"),
             "sunRays": ("", 0, 300, 25, " %"),
             "sunRayStep": ("", 1, 20, 1, ""),
             "cloudSoft": ("", 0, 100, 10, " %"),
             "fleeceClouds": ("", 0, 100, 10, " %"),
             "lowClouds": ("", 0, 200, 10, " %"),
             "weatherPace": ("", 10, 200, 10, " %"),
             "weatherOvercast": ("", 0, 100, 5, " %"),
             "weatherRain": ("", 0, 100, 5, " %"),
             "weatherStorm": ("", 0, 100, 5, " %"),
             "weatherGale": ("", 0, 100, 5, " %"),
             "weatherApril": ("", 0, 100, 5, " %"),
             "weatherFog": ("", 0, 100, 5, " %"),
             "windStrength": ("", 0, 200, 10, " %"),
             "wetnessStrength": ("", 0, 200, 10, " %"),
             "steam": ("", 0, 200, 10, " %"),
             "windowRange": ("Echte Fenster, Sichtweite (dahinter leuchten bewohnte nur):", 50, 300, 10, " m"),
             "stainedGlass": ("", 0, 200, 10, " %"),
             "normalMapStrength": ("", 0, 200, 10, " %"),
             "drawDistance": ("", 100, 600, 50, " %"),
             "bloomStrength": ("", 0, 100, 5, " %"),
             "dofStrength": ("", 0, 100, 5, " %"),
             "sharpenStrength": ("", 0, 100, 5, " %"),
             "lampShadowRange": ("Lampen und Feuer werfen Schatten bis (fernere leuchten nur):", 20, 300, 10, " m"),
             "sunShadowRange": ("Kleine Dinge werfen Sonnenschatten bis:", 100, 1000, 50, " m")}
    colour = QtWidgets.QPushButton("Farbe neuer Questeinträge")

    def show_colour(value):
        known = QtGui.QColor("#" + value).isValid()
        colour.setStyleSheet(f"background-color: #{value}; color: black" if known else "")

    def pick_colour():
        chosen = QtWidgets.QColorDialog.getColor(QtGui.QColor("#" + cfg["values"].get("logColor", "FFC040")), win)
        if chosen.isValid():
            cfg["values"]["logColor"] = chosen.name()[1:].upper()
            save_config(cfg)
            show_colour(cfg["values"]["logColor"])

    show_colour(cfg["values"].get("logColor", "FFC040"))
    colour.clicked.connect(pick_colour)

    def add_switch(column, name):
        box = QtWidgets.QCheckBox(TITLES[name])
        box.setToolTip(PATCHES[name])
        box.setChecked(bool(cfg["patches"].get(name)))
        box.toggled.connect(lambda on, name=name: (cfg["patches"].update({name: on}), save()))
        column.addWidget(box)
        boxes[name] = box

    def add_value_switch(column, name):
        box = QtWidgets.QCheckBox(TITLES[name])
        box.setChecked(bool(cfg["values"].get(name, VALUES[name])))
        box.toggled.connect(lambda on, name=name: (cfg["values"].update({name: int(on)}), save()))
        column.addWidget(box)
        values[name] = box

    def set_number(box, name, value):
        # the kinds of weather share the days
        if name in WEATHER_SHARES:
            rest = 100 - sum(int(cfg["values"].get(other, VALUES[other])) for other in WEATHER_SHARES if other != name)
            if value > max(0, rest):
                box.setValue(max(0, rest))
                return
        cfg["values"].update({name: value})
        save()

    def add_number(column, name):
        text, low, high, step, unit = spins[name]
        box = QtWidgets.QSpinBox()
        box.setRange(low, high)
        box.setSingleStep(step)
        box.setSuffix(unit)
        box.setValue(int(cfg["values"].get(name, VALUES[name])))
        box.valueChanged.connect(lambda value, box=box, name=name: set_number(box, name, value))
        box.setToolTip(text.rstrip(":"))
        row = QtWidgets.QHBoxLayout()
        row.addWidget(QtWidgets.QLabel(TITLES[name] + ":"))
        row.addWidget(box)
        row.addStretch()
        column.addLayout(row)
        numbers[box] = name

    for title, pages in GROUPS.items():
        page = QtWidgets.QWidget()
        column = QtWidgets.QVBoxLayout(page)
        for heading, names in pages.items():
            if len(pages) > 1:
                column.addWidget(QtWidgets.QLabel(f"<b>{heading}</b>"))
            for name in names:
                if name in PATCHES:
                    add_switch(column, name)
                elif name in spins:
                    add_number(column, name)
                elif name == "logColor":
                    column.addWidget(colour, alignment=QtCore.Qt.AlignLeft)
                else:
                    add_value_switch(column, name)
        column.addStretch()
        scroll = QtWidgets.QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setWidget(page)
        tabs.addTab(scroll, title)
    original = QtWidgets.QWidget()
    column = QtWidgets.QVBoxLayout(original)
    note = QtWidgets.QLabel()
    note.setWordWrap(True)
    column.addWidget(note)
    originals = []  # option, box that holds it, control

    def show_originals():
        mod = selected()
        note.setText("Einstellungen des Spiels selbst, angezeigt für " + (mod.title if mod else "keine Mod") +
                     ". Nur was mit „festlegen“ angehakt ist, schreibt der Starter vor jedem Start (für alle Mods); "
                     "alles andere bleibt, wie es die Gothic.ini und das Menü im Spiel sagen.")
        for option, hold, control in originals:
            value, pinned = original_value(cfg, mod, option)
            found = number(value)
            choices = option[3]
            hold.blockSignals(True)
            control.blockSignals(True)
            hold.setChecked(pinned)
            if choices is None:
                control.setChecked(bool(found))
            elif choices == "percent":
                control.setValue(round(min(max(found or 0, 0), 1) * 100))
            elif isinstance(choices, tuple):
                control.setValue(int(found or 0))
            else:
                index = control.findData(str(found))
                if index < 0:
                    control.addItem(str(found), str(found))
                    index = control.count() - 1
                control.setCurrentIndex(index)
            hold.blockSignals(False)
            control.blockSignals(False)

    def set_original(name, value):
        pin(cfg, name, value)
        save_config(cfg)
        show_originals()

    def add_original(option):
        section, key, title, choices, _, _, help_text = option
        name = f"{section}.{key}"
        row = QtWidgets.QHBoxLayout()
        hold = QtWidgets.QCheckBox("festlegen")
        row.addWidget(hold)
        label = QtWidgets.QLabel(title + ":")
        row.addWidget(label)
        if choices is None:
            control = QtWidgets.QCheckBox()
            control.toggled.connect(lambda on: set_original(name, str(int(on))))
        elif choices == "percent" or isinstance(choices, tuple):
            control = QtWidgets.QSpinBox()
            if choices == "percent":
                control.setRange(0, 100)
                control.setSingleStep(5)
                control.setSuffix(" %")
                control.valueChanged.connect(lambda value: set_original(name, f"{value / 100:.2f}"))
            else:
                control.setRange(choices[0], choices[1])
                control.setSuffix(choices[2])
                control.valueChanged.connect(lambda value: set_original(name, str(value)))
        else:
            control = QtWidgets.QComboBox()
            for value, text in choices:
                control.addItem(text, value)
            control.activated.connect(lambda index, box=control: set_original(name, box.itemData(index)))

        def toggled(on):
            set_original(name, original_value(cfg, selected(), option)[0] if on else None)

        hold.toggled.connect(toggled)
        for widget in (label, control):
            widget.setToolTip(help_text)
        row.addWidget(control)
        row.addStretch()
        column.addLayout(row)
        originals.append((option, hold, control))

    for heading, options in ORIGINAL.items():
        column.addWidget(QtWidgets.QLabel(f"<b>{heading}</b>"))
        for option in options:
            add_original(option)
    column.addStretch()
    scroll = QtWidgets.QScrollArea()
    scroll.setWidgetResizable(True)
    scroll.setWidget(original)
    tabs.addTab(scroll, "Gothic")
    layout.addWidget(tabs)
    buttons = QtWidgets.QHBoxLayout()
    layout.addLayout(buttons)

    def button(text, slot):
        b = QtWidgets.QPushButton(text)
        b.clicked.connect(slot)
        buttons.addWidget(b)

    def refresh():
        table.clear()
        for mod in find_mods(cfg):
            source = ("Eigene Mod" if mod.local else
                      f"Spine {mod.overlay.name}" if mod.overlay else "Installation")
            item = QtWidgets.QTreeWidgetItem([mod.title, mod.version, source])
            item.setData(0, QtCore.Qt.UserRole, mod)
            table.addTopLevelItem(item)
        for column in range(3):
            table.resizeColumnToContents(column)

    def selected():
        item = table.currentItem()
        return item.data(0, QtCore.Qt.UserRole) if item else None

    def show_light(*_):
        mod = selected()
        held.setVisible(bool(mod and mod.forced))
        if mod and mod.forced:
            held.setText("Von der Mod festgelegt: " + ", ".join(f"{k}={v}" for k, v in mod.forced.items()))
        if mod:
            value = light_of(cfg, mod)
            while light.count() > len(LIGHT_OFFERED):
                light.removeItem(light.count() - 1)
            if value not in LIGHT_OFFERED:
                light.addItem(LIGHT[value], value)
            light.setCurrentIndex(light.findData(value))

    def set_light(index):
        mod = selected()
        if mod:
            cfg["light"][mod.key] = light.itemData(index)
            save()

    def show_settings():
        for widget in [*boxes.values(), *values.values(), *numbers]:
            widget.blockSignals(True)
        for name, box in boxes.items():
            box.setChecked(bool(cfg["patches"].get(name)))
        for name, box in values.items():
            box.setChecked(bool(cfg["values"][name]))
        for widget, name in numbers.items():
            widget.setValue(int(cfg["values"][name]))
        for widget in [*boxes.values(), *values.values(), *numbers]:
            widget.blockSignals(False)
        show_colour(cfg["values"]["logColor"])
        show_light()
        show_preset()
        show_originals()

    def sync(*_):
        """Show what was changed in the game meanwhile."""
        if app.applicationState() == QtCore.Qt.ApplicationActive and adopt_settings(cfg):
            show_settings()

    def set_preset(index):
        level = quality.itemData(index)
        if level:
            adopt_settings(cfg)
            apply_preset(cfg, level)
            save_config(cfg)
            show_settings()

    quality.activated.connect(set_preset)
    show_preset()
    app.applicationStateChanged.connect(sync)
    table.currentItemChanged.connect(show_light)
    table.currentItemChanged.connect(lambda *_: show_originals())
    light.activated.connect(set_light)

    def play():
        item = table.currentItem()
        if item is None:
            return
        sync()
        extra = (["-window"] if in_window.isChecked() else []) + (["-devmode"] if marvin.isChecked() else [])
        try:
            start(cfg, item.data(0, QtCore.Qt.UserRole), extra)
        except OSError as error:
            QtWidgets.QMessageBox.critical(win, "Start fehlgeschlagen", str(error))

    def add(kind, title):
        folder = QtWidgets.QFileDialog.getExistingDirectory(win, title)
        if folder and folder not in cfg[kind]:
            cfg[kind].append(folder)
            save_config(cfg)
            refresh()

    def choose():
        mod = selected()
        if mod is None:
            return
        dialog = QtWidgets.QDialog(win)
        dialog.setWindowTitle(f"Grafik aus anderen Mods: {mod.title}")
        dialog.resize(620, 480)
        column = QtWidgets.QVBoxLayout(dialog)
        tree = QtWidgets.QTreeWidget()
        tree.setHeaderHidden(True)
        column.addWidget(tree)
        override = QtWidgets.QCheckBox("Auch ersetzen, was diese Mod selbst mitbringt")
        override.setChecked(bool(graphics_of(cfg, mod).get("override")))
        column.addWidget(override)
        offered = gfxpack.offers(mod, find_mods(cfg))

        def fill():
            tree.blockSignals(True)
            tree.clear()
            for source, full, free in offered:
                top = QtWidgets.QTreeWidgetItem(tree, [source.title])
                chosen = graphics_of(cfg, mod).get("from", {}).get(source.key, [])
                for category, text in gfxpack.CATEGORIES.items():
                    count = (full if override.isChecked() else free)[category]
                    if not full[category]:
                        continue
                    note = f"{text}: {count} {gfxpack.UNITS[category]}"
                    if count < full[category]:
                        note += f" ({full[category] - count} weitere hat diese Mod selbst)"
                    item = QtWidgets.QTreeWidgetItem(top, [note])
                    item.setData(0, QtCore.Qt.UserRole, (source.key, category))
                    item.setCheckState(0, QtCore.Qt.Checked if category in chosen else QtCore.Qt.Unchecked)
                top.setExpanded(True)
            tree.blockSignals(False)

        def ticked(item, _):
            key, category = item.data(0, QtCore.Qt.UserRole)
            chosen = set(graphics_of(cfg, mod).get("from", {}).get(key, []))
            (chosen.add if item.checkState(0) == QtCore.Qt.Checked else chosen.discard)(category)
            choose_graphics(cfg, mod, key, chosen)

        def overriding(on):
            override_graphics(cfg, mod, on)
            fill()

        fill()
        if not offered:
            column.addWidget(QtWidgets.QLabel("Keine andere installierte Mod hat Modelle oder Texturen für diese."))
        tree.itemChanged.connect(ticked)
        override.toggled.connect(overriding)
        close = QtWidgets.QDialogButtonBox(QtWidgets.QDialogButtonBox.Close)
        close.rejected.connect(dialog.reject)
        column.addWidget(close)
        dialog.exec()

    graphics.clicked.connect(choose)

    def open_folder():
        item = table.currentItem()
        if item:
            path = Path(cfg["workdir"]) / item.data(0, QtCore.Qt.UserRole).key
            path.mkdir(parents=True, exist_ok=True)
            subprocess.Popen(["xdg-open", str(path)])

    button("Gothic-Ordner …", lambda: add("games", "Gothic-Installation wählen"))
    button("Spine-Ordner …", lambda: add("spine", "Spine-Ordner \"mods\" wählen"))
    def show_gaps():
        dialog = QtWidgets.QDialog(win)
        dialog.setWindowTitle("Was den Mods beim Spielen fehlte")
        dialog.resize(900, 600)
        text = QtWidgets.QPlainTextEdit(gap_report(cfg))
        text.setReadOnly(True)
        text.setLineWrapMode(QtWidgets.QPlainTextEdit.NoWrap)
        QtWidgets.QVBoxLayout(dialog).addWidget(text)
        dialog.exec()

    button("Spielstände/Log", open_folder)
    button("Fehlliste", show_gaps)
    buttons.addStretch()
    def show_edits(*_):
        item = table.currentItem()
        mod = item.data(0, QtCore.Qt.UserRole) if item else None
        edited = mod is not None and has_edits(cfg, mod)
        with_edits.setEnabled(edited)
        with_edits.setChecked(edited and plays_edits(cfg, mod))

    def switch_edits(on):
        item = table.currentItem()
        if item is not None:
            set_edits(cfg, item.data(0, QtCore.Qt.UserRole), on)

    def edit_level():
        item = table.currentItem()
        if item is None:
            return
        import welteditor
        mod = item.data(0, QtCore.Qt.UserRole)
        saved = edit_folder(cfg, mod) / "_work" / "Data" / "Worlds"
        names = ["Startwelt der Mod"] + sorted({p.stem.upper() + ".ZEN" for p in saved.glob("*") if p.suffix.upper() in (".ZEN", ".FARLANDS")})
        name, ok = QtWidgets.QInputDialog.getItem(win, "Welt bearbeiten", "Welche Welt soll der Welteditor öffnen?", names, 0, True)
        if not ok or not name.strip():
            return
        try:
            welteditor.edit(cfg, mod, None if name == names[0] else name.strip())
        except SystemExit as error:
            QtWidgets.QMessageBox.critical(win, "Welteditor", str(error))

    with_edits.clicked.connect(switch_edits)
    table.currentItemChanged.connect(show_edits)
    show_edits()
    button("Welt bearbeiten …", edit_level)
    button("Starten", play)
    table.itemDoubleClicked.connect(lambda *_: play())
    refresh()
    show_originals()
    win.show()
    return app.exec()


def main(argv):
    cfg = load_config()
    adopt_settings(cfg)
    if not argv:
        return window(cfg)
    command, *rest = argv
    if command == "list":
        for mod in find_mods(cfg):
            print(f"{mod.key:24} {mod.title} {mod.version}  [{mod.overlay or mod.game}]")
    elif command == "preset":
        if rest:
            if rest[0] not in LEVELS:
                sys.exit(f"unknown preset: {rest[0]}")
            apply_preset(cfg, rest[0])
            save_config(cfg)
        print(preset_of(cfg) or "custom")
    elif command == "freeze":
        print("eingefroren:", freeze(cfg))
    elif command == "gaps":
        print(gap_report(cfg, rest[0] if rest else None))
    elif command == "graphics" and len(rest) in (1, 3):
        mods = find_mods(cfg)
        mod = next((m for m in mods if m.key == rest[0]), None)
        if mod is None:
            sys.exit(f"unknown mod: {rest[0]}")
        if len(rest) == 1:
            choice = graphics_of(cfg, mod)
            print(f"override {'on' if choice.get('override') else 'off'}")
            for source, full, free in gfxpack.offers(mod, mods):
                for category in gfxpack.CATEGORIES:
                    if full[category]:
                        mark = "x" if category in choice.get("from", {}).get(source.key, []) else " "
                        print(f"[{mark}] {source.key} {category}: {free[category]} ({full[category]})")
        elif rest[1] == "override" and rest[2] in ("on", "off"):
            override_graphics(cfg, mod, rest[2] == "on")
        else:
            wanted = [] if rest[2] == "off" else rest[2].split(",")
            if not any(m.key == rest[1] for m in mods) or set(wanted) - set(gfxpack.CATEGORIES):
                sys.exit(__doc__)
            choose_graphics(cfg, mod, rest[1], wanted)
    elif command == "start" and rest:
        mod = next((m for m in find_mods(cfg) if m.key == rest[0]), None)
        if mod is None:
            sys.exit(f"unknown mod: {rest[0]}")
        return start(cfg, mod, rest[1:]).wait()
    elif command in ("add-game", "add-spine") and len(rest) == 1:
        folder = str(Path(rest[0]).expanduser().resolve())
        kind = "games" if command == "add-game" else "spine"
        if folder not in cfg[kind]:
            cfg[kind].append(folder)
            save_config(cfg)
    else:
        sys.exit(__doc__)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
