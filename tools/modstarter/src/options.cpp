#include "options.h"

#include <QCoreApplication>
#include <QStringList>

using namespace Options;

// lupdate knows this name, see CMakeLists.txt
#define T(text) QT_TRANSLATE_NOOP("Options", text)

static QVector<int> steps(int from, int to, int step) {
  QVector<int> ret;
  for(int i=from; i<=to; i+=step)
    ret.push_back(i);
  return ret;
  }

const QVector<Default>& Options::patches() {
  static const QVector<Default> ret = {
    {"xpBar",          true },
    {"sprint",         true },
    {"quickLoot",      true },
    {"quickLootItems", true },
    {"quickLootNoTheft",true},
    {"quickLootMouse", false},
    {"allView",        false},
    {"allViewPause",   true },
    {"questReady",     false},
    {"numberSlots",    false},
    {"advInventory",   true },
    {"itemPreview",    true },
    {"orderedLog",     true },
    {"stats",          true },
    {"itemLocator",    true },
    {"itemLocatorLoot",true },
    {"ownedHint",      true },
    {"compass",        true },
    {"muteSmalltalk",  false},
    {"autosave",       true },
    {"saveLock",       true },
    {"smoothCollision",false},
    {"freeAimAll",     false},
    {"moonPhases",     true },
    {"noFriendlyFire", true },
    {"pickLockHelper", true },
    {"generatedMap",   false},
    {"speedFreak",     true },
    {"attackBuffer",   true },
    {"holdToShoot",    true },
    {"learnPreview",   true },
    {"walkToUse",      false},
    {"barterTrade",    false},
    {"traderPurse",    false},
    {"dodgeByDistance", true },
    {"backParry",      true },
    {"splash",         false},
    {"bloom",          false},
    {"dof",            false},
    {"dofGameplay",    false},
    {"fireDamage",     false},
    {"sharpen",        false},
    {"smoothTextures", true },
    {"weather",        false},
    {"bumpMapping",    false},
    {"waterRipples",   true },
    {"waterFoam",      true },
    {"waterCoast",     true },
    {"waveSwim",       false},
    {"boatRocking",    true },
    {"clouds3d",       false},
    {"cloudsFromSky",  true },
    {"normalMaps",     true },
    {"openSea",        true },
    {"distantLands",   true },
    {"distantLandsBarrier", false},
        {"windAllTrees",   false},
    {"grassBend",      true },
    {"wetness",        true },
    {"hailLayer",      true },
    {"footprints",     true },
    {"weatherSteps",   true },
    {"rimBackFaces",   false},
    {"rimSlopes",      false},
    {"fixSmearedTextures", true},
    {"realWindows",    false},
    {"innerWindows",   false},
    {"smoothAnims",    true },
    {"footIk",         true },
    {"moveLean",       true },
    {"pathShortcuts",  false},
    {"skipUnseenWalk", false},
    {"lookAtPeople",   true },
    {"drawInTalk",     true },
    {"followDirect",   true },
    {"cloudShadowExact",true },
    {"cloudsCoarse",   false},
    {"cloudsSkipHidden",false},
    {"localFog",       false},
    {"initOnLoad",     true },
    {"stateLoopSecond",true },
    {"emptyTriggerIgnored", true },
    {"climbOnlyUp",    true },
    {"carryStuckNpc",  true },
    };
  return ret;
  }

const QVector<Default>& Options::values() {
  static const QVector<Default> ret = {
    {"diveAngle",            65      },
    {"diveByLook",           0       },
    {"sprintStrength",       40      },
    {"logColor",             "FFC040"},
    {"questNeeds",           0       },
    {"bloomStrength",        30      },
    {"dofStrength",          50      },
    {"sharpenStrength",      50      },
    {"normalMapStrength",   100      },
    {"speedFreakMultiplier", 3       },
    {"splashEnemies",        2       },
    {"splashDistance",       300     },
    {"meleeReach",           30      },
    {"aimSpread",           100      },
    {"autosaveMinutes",      5       },
    {"autosaveSlots",        3       },
    {"autosaveEvents",       0       },
    {"weatherOvercast",      25      },
    {"weatherRain",          15      },
    {"weatherStorm",         5       },
    {"weatherFog",           10      },
    {"weatherGale",          5       },
    {"weatherApril",         10      },
    {"seaStrength",          100     },
    {"hazeStrength",         100     },
    {"sunRays",              100     },
    {"sunRayStep",             2     },
    {"fogStrength",          100     },
    {"fleeceClouds",         0       },
    {"cloudSoft",            50      },
    {"lowClouds",            100     },
    {"groundFog",            100     },
    {"drawDistance",         300     },
    {"dayLength",             14     },
    {"duskLength",           200     },
    {"moonLight",            100     },
    {"weatherPace",           50     },
    {"windStrength",         100     },
    {"grassDensity",           0     },
    {"flowerDensity",          0     },
    {"grassDistance",         40     },
    {"grassThinning",        100     },
    {"wetnessStrength",      100     },
    {"steam",                100     },
    {"flameLightSmall",      100     },
    {"lightReach",           100     },
    {"lampsAtNight",         1       },
    {"lanternGlow",          1       },
    {"campfiresRest",        1       },
    {"homeLights",           1       },
    {"flameLightLarge",      100     },
    {"fireRadius",           0       },
    {"npcTorches",           1       },
    {"torchInFight",         1       },
    {"spellGlow",            1       },
    {"mageLight",            1       },
    {"sprintLeftShift",      1       },
    {"npcPeaceRadius",       10      },
    {"npcTorchDawn",         60      },
    {"npcTorchDusk",         45      },
    {"npcTorchShadowRadius", 15      },
    {"npcTorchLightDistance", 8      },
    {"heatHaze",             100     },
    {"darkSight",            0       },
    {"darkCaves",            0       },
    {"skyLight",             0       },
    {"realFire",             0       },
    {"realWindowsMode",      0       },
    {"windowRange",          120     },
    {"lampShadowRange",      60      },
    {"sunShadowRange",       300     },
    {"farView",              5       },
    {"distantLandsDetail",   1       },
    {"distantLandsHaze",     100     },
    {"stainedGlass",         100     },
    {"minBrightness",        0       },
    {"nightBrightness",      100     },
    {"interfaceSize",        100     },
    {"inventoryScale",       100     },
    {"invMaxColumns",        5       },
    {"itemPreviewSize",      50      },
    {"locatorStyle",          1      },
    {"locatorColors",         1      },
    {"locatorSize",         100      },
    {"locatorRange",         20      },
    {"locatorOpacity",      100      },
    };
  return ret;
  }

// As in common/ui/modoptions.cpp and scripts/modstarter.py
const QVector<Preset>& Options::presets() {
  static const QVector<Preset> ret = {
    {"drawDistance",      {100,  300,  500}},
    {"clouds3d",          {0,    0,    1  }},
    {"sunRays",           {0,    100,  100}, true},
    {"lowClouds",         {0,    100,  100}, true},
    {"groundFog",         {0,    100,  100}, true},
    {"steam",             {0,    100,  100}, true},
    {"giMethod",          {0,    0,    3  }},
    {"zCloudShadowScale", {0,    1,    1  }},
    {"bloom",             {0,    1,    1  }},
    {"sharpen",           {0,    1,    1  }},
    {"heatHaze",          {0,    100,  100}, true},
    {"bumpMapping",       {0,    1,    1  }},
    {"normalMaps",        {0,    1,    1  }},
    {"stainedGlass",      {0,    100,  100}, true},
    {"lampShadowRange",   {30,   60,   60 }},
    {"sunShadowRange",    {100,  300,  300}},
    };
  return ret;
  }

const QStringList& Options::levels() {
  static const QStringList ret = {"low", "medium", "high"};
  return ret;
  }

const QVector<PatchFiles>& Options::patchFiles() {
  static const QVector<PatchFiles> ret = {
    {"sprint",  {"330"}       },
    {"stats",   {"361", "625"}},
    {"compass", {"357"}       },
    {"muteSmalltalk", {"214"} },
    };
  return ret;
  }

const QVector<Page>& Options::pages() {
  static const auto percent = steps(0,100,5);

  static const QVector<Page> ret = {
    {"display", T("Spielhilfen und Inventar"), T("Anzeigen, Inventar, Sammelbildschirm und Komfort."), {
      {T("Anzeige"), {
        {"interfaceSize", Kind::Range, T("Oberflächengröße"), T("Größe von Menüs, Logbuch, Inventar, Dialogen und Anzeigen."), nullptr, steps(70,250,10), T(" %")},
        {"xpBar",       Kind::Switch, T("Erfahrungsleiste"), T("Zeigt oben rechts die Erfahrung bis zur nächsten Stufe.")},
        {"stats",       Kind::Switch, T("Werte anzeigen"), T("Zeigt Zeit, Lernpunkte, Erfahrung, Gold und Munition dauernd an.")},
        {"compass",     Kind::Switch, T("Kompass"), T("Zeigt oben rechts einen Kompass.")},
        {"orderedLog",  Kind::Switch, T("Questlog sortieren"), T("Quests mit neuen Einträgen stehen oben und sind farbig.")},
        {"logColor",    Kind::Color,  T("Farbe für Neues"), T("Die Farbe der Quests mit neuen Einträgen."), "orderedLog"},
        {"questNeeds",  Kind::Range,  T("Quest-Gegenstände"), T("Das Logbuch nennt, was noch zu besorgen ist: 0 aus, 1 nur Erwähntes, 2 alles."), nullptr, {0,1,2}, T("")},
        }},
      {T("Inventar und Beute"), {
        {"quickLoot",      Kind::Switch, T("Quickloot"), T("Taste G nimmt alles aus der Leiche oder offenen Truhe im Fokus.")},
        {"quickLootItems", Kind::Switch, T("Auch lose Sachen"), T("G sammelt auch Herumliegendes ein."), "quickLoot"},
        {"quickLootNoTheft",Kind::Switch,T("Fremdes lassen"), T("G nimmt nie, was jemandem gehört, weder vom Boden noch aus Truhen."), "quickLoot"},
        {"quickLootMouse", Kind::Switch, T("Rechte Maustaste"), T("Bei weggesteckter Waffe plündert auch die rechte Maustaste."), "quickLoot"},
        {"advInventory",   Kind::Switch, T("Inventar-Reiter"), T("Reiter mit Q und E, Suche mit F und eigener Bestand beim Handel.")},
        {"inventoryScale", Kind::Range,  T("Inventargröße"), T("Größe von Feldern, Reitern und Texten, soweit Platz ist."), nullptr, steps(70,200,10), T(" %")},
        {"invMaxColumns",  Kind::Range,  T("Inventarspalten"), T("Anzahl der Gegenstände nebeneinander, soweit Platz ist."), nullptr, steps(3,15,1)},
        {"itemPreview",    Kind::Switch, T("Großes Bild"), T("Der gewählte Gegenstand dreht sich groß im Vordergrund.")},
        {"itemPreviewSize",Kind::Range,  T("Größe des Bildes"), T("Anteil der Bildschirmhöhe, den das Bild einnimmt."), "itemPreview", steps(20,90,5), T(" %")},
        }},
      {T("Markierungen"), {
        {"itemLocator", Kind::Switch, T("Gegenstände finden"), T("Solange V gedrückt ist, werden Gegenstände in der Nähe markiert.")},
        {"itemLocatorLoot", Kind::Switch, T("Auch Beute"), T("V markiert dann auch Truhen und Leichen mit Beute."), "itemLocator"},
        {"locatorStyle",   Kind::Range, T("Art der Markierung"), T("0 Punkt, 1 Punkt mit Namen, 2 Rahmen um den Gegenstand, 3 Drahtkugel."), "itemLocator", {0,1,2,3}, T("")},
        {"locatorColors",  Kind::Range, T("Farben"), T("0 nach Art, 1 nach Besitz: Grün frei, Rot fremd, Gold Quest."), "itemLocator", {0,1}, T("")},
        {"locatorSize",    Kind::Range, T("Größe"), T("Größe der Markierungen und Namen."), "itemLocator", steps(50,300,25), T(" %")},
        {"locatorRange",   Kind::Range, T("Reichweite"), T("Wie weit entfernt markiert wird, auch hinter Wänden."), "itemLocator", {5,10,15,20,30,40,60}, T(" m")},
        {"locatorOpacity", Kind::Range, T("Deckkraft"), T("Niedriger lässt die Welt durchscheinen."), "itemLocator", steps(20,100,10), T(" %")},
        {"ownedHint",      Kind::Switch, T("Eigentum zeigen"), T("Was jemandem gehört, ist rot und sagt es beim Ansehen.")},
        }},
      {T("Sammelbildschirm"), {
        {"allView",      Kind::Switch, T("Alles auf einem"), T("Die Tasten für Inventar, Charakter und Logbuch öffnen einen Bildschirm mit allem und dem Handwerk.")},
        {"allViewPause", Kind::Switch, T("Spiel wartet"), T("Solange der Sammelbildschirm offen ist, steht das Spiel."), "allView"},
        {"questReady",   Kind::Switch, T("Meldung: beisammen"), T("Eine Meldung, sobald alle Gegenstände für eine laufende Quest im Inventar sind.")},
        {"numberSlots",  Kind::Switch, T("Schnellplätze"), T("Gegenstände auf 1 bis 0 (im Inventar Umschalt und Zahl). Ein belegter Platz übernimmt seine Taste.")},
        }},
      {T("Speichern"), {
        {"autosave",        Kind::Switch, T("Autom. speichern"), T("Speichert von selbst, aber nie in Kämpfen und Gesprächen.")},
        {"autosaveMinutes", Kind::Range,  T("Zeitabstand"), T("Zeit zwischen zwei automatischen Spielständen."), "autosave", {1,2,3,5,10,15,20,30,45,60}, T(" min")},
        {"autosaveSlots",   Kind::Range,  T("Spielstände"), T("So viele Stände bleiben erhalten, bevor der älteste überschrieben wird."), "autosave", steps(1,10,1)},
        {"autosaveEvents",  Kind::Switch, T("Auch nach Quests"), T("Speichert auch nach gelösten Quests und bei neuen Kapiteln."), "autosave"},
        {"saveLock",        Kind::Switch, T("Speicherverbot der Mods"), T("Kein Speichern in den Szenen und Kämpfen, in denen der Mod es verbietet.")},
        }},
      {T("Komfort"), {
        {"speedFreak",           Kind::Switch, T("Zeitraffer"), T("Taste Y schaltet die schnellere Spielgeschwindigkeit an und aus.")},
        {"speedFreakMultiplier", Kind::Range,  T("Tempo"), T("So viel Mal schneller als normal."), "speedFreak", steps(2,10,1), T("-fach")},
        {"pickLockHelper", Kind::Switch, T("Schlossknack-Hilfe"), T("Zeigt die bisher richtigen Drehungen am Schloss.")},
        {"generatedMap",   Kind::Switch, T("Gezeichnete Karten"), T("Welt- und Stadtkarte werden aus der Welt selbst gezeichnet, auf Pergament.")},
        {"learnPreview", Kind::Switch, T("Lehrer-Vorschau"), T("Beim Lernen: neuer Wert, Kosten und übrige Lernpunkte.")},
        {"walkToUse", Kind::Switch, T("Hinlaufen"), T("Der Held läuft zu dem, was er benutzen will, statt „zu weit weg“ zu sagen oder hinzuspringen; jede Bewegung bricht ab.")},
        {"barterTrade", Kind::Switch, T("Tauschhandel"), T("Handeln wie in Gothic 1: beide Seiten legen ein Angebot, dann bestätigst du den Tausch.")},
        {"traderPurse", Kind::Switch, T("Händlerkasse"), T("Ein Händler zahlt nur aus, was er hat: ein Budget, je Kapitel erneuert, und was du ihm gezahlt hast."), "barterTrade"},
        }},
      {T("Korrekturen"), {
        {"initOnLoad",         Kind::Switch, T("Init beim Laden"), T("Init_Global und Init_<Welt> laufen nach jedem Laden eines Spielstands erneut; aus: nur bei Mods mit Ikarus.")},
        {"stateLoopSecond",    Kind::Switch, T("Zustandsschleife je Sekunde"), T("Die Schleife eines Zustands läuft mindestens einmal je Sekunde; aus: einmal je Wahrnehmungszeit (Vorgabe 5 s).")},
        {"emptyTriggerIgnored",Kind::Switch, T("Leere Auslöser treffen niemanden"), T("Ein Auslöser ohne Ziel trifft nichts; aus: alle unbenannten Objekte.")},
        {"climbOnlyUp",        Kind::Switch, T("Nur bergauf klettern"), T("Auf dem Weg klettern Figuren nur, wenn ihr Wegpunkt mehr als 1 m höher liegt.")},
        {"carryStuckNpc",      Kind::Switch, T("Festhängende versetzen"), T("Wer seinem Wegpunkt 20 s lang nicht näher kommt, wird dorthin versetzt.")},
        }},
      }},
    {"play", T("Held und Leute"), T("Bewegung, Kampf und wie sich Leute verhalten."), {
      {T("Bewegung"), {
        {"sprint",         Kind::Switch, T("Sprinten"), T("Rechte Umschalttaste halten: schneller laufen, Begleiter halten mit.")},
        {"sprintLeftShift", Kind::Switch, T("Mit links Umschalt"), T("Sprinten auf der linken Umschalttaste, Gehen auf der rechten."), "sprint"},
        {"sprintStrength", Kind::Range,  T("Nötige Stärke"), T("So viel Stärke braucht der Held zum Sprinten."), "sprint", steps(0,200,10)},
        {"smoothCollision",Kind::Switch,T("An Kanten abrollen"), T("Der Held gleitet an Wänden und um Ecken, statt hängenzubleiben.")},
        {"diveByLook", Kind::Switch, T("Tauchen durch Blick"), T("Aus: Getaucht wird nur mit C oder der Sprungtaste.")},
        {"smoothAnims",    Kind::Switch, T("Weiche Animationen"), T("Animationen gehen weich ineinander über, statt zu springen.")},
        {"footIk",         Kind::Switch, T("Füße auf dem Boden"), T("Füße stehen auf Treppen und Hängen, statt zu schweben.")},
        {"moveLean",       Kind::Switch, T("In Kurven legen"), T("Figuren legen sich in Kurven, beim Anlaufen und beim Bremsen.")},
        }},
      {T("Nahkampf"), {
        {"noFriendlyFire", Kind::Switch, T("Freunde schonen"), T("Ein erster Hieb verletzt Freunde nicht, ein zweiter auf denselben Freund zählt.")},
        {"attackBuffer",   Kind::Switch, T("Schläge merken"), T("Ein Schlag, gedrückt beim Taumeln oder Parieren, folgt gleich danach.")},
        {"meleeReach",     Kind::Range,  T("Zusätzliche Hiebweite"), T("So viel weiter als im Spiel reichen die Hiebe des Helden."), nullptr, steps(0,80,10), T(" cm")},
        {"dodgeByDistance", Kind::Switch, T("Nur Abstand schützt"), T("Wer in Reichweite bleibt, wird trotz Rückwärtssprung getroffen.")},
        {"backParry",      Kind::Switch, T("Rückwärts pariert"), T("Mit Schwert oder Axt werden Hiebe pariert, während der Held zurückweicht.")},
        {"splash",         Kind::Switch, T("Rundumhiebe"), T("Hiebe treffen mehrere Gegner, was die Balance ändert.")},
        {"splashEnemies",  Kind::Range,  T("Weitere Gegner"), T("So viele weitere Gegner trifft ein Hieb."), "splash", steps(1,10,1)},
        {"splashDistance", Kind::Range,  T("Hieb-Reichweite"), T("So weit dürfen die weiteren Gegner entfernt sein."), "splash", steps(100,600,50), T(" cm")},
        }},
      {T("Bogen und Armbrust"), {
        {"freeAimAll",     Kind::Switch, T("Freies Zielen"), T("Bogen und Armbrust mit Schulterkamera und Fadenkreuz.")},
        {"aimSpread",      Kind::Range,  T("Streuung"), T("Wie weit Pfeile danebengehen können, mit Talent weniger."), nullptr, steps(0,300,10), T(" %")},
        {"holdToShoot",    Kind::Switch, T("Dauerschuss"), T("Pfeil-hoch gehalten schießen Bogen und Armbrust weiter, und Zauber werden wiederholt.")},
        }},
      {T("Leute"), {
        {"muteSmalltalk",  Kind::Switch, T("Kein Geplauder"), T("Das Gemurmel der Leute untereinander ist still (braucht den Spine-Patch Small Talk STFU).")},
        {"lookAtPeople",   Kind::Switch, T("Blickkontakt"), T("Im Gespräch wenden sich Kopf und Schultern dem Gegenüber zu.")},
        {"drawInTalk",     Kind::Switch, T("Waffe im Gespräch"), T("Während geredet wird, lassen sich Waffen und Zauber ziehen und wegstecken; nicht während die Antworten zur Wahl stehen.")},
        {"followDirect",   Kind::Switch, T("Folgen ohne Umwege"), T("Wer dir folgt, läuft gerade oder auf deiner Spur, wenn der Weg frei ist.")},
        {"pathShortcuts",  Kind::Switch, T("Ecken abkürzen"), T("Figuren lassen eine Ecke ihres Weges aus, wenn der gerade Weg dorthin frei ist.")},
        {"skipUnseenWalk", Kind::Switch, T("Wege vorspulen"), T("Wen man nicht sieht, der wird auf seinem Weg ein Stück vorgerückt.")},
        {"npcPeaceRadius",  Kind::Range,  T("Friedensradius"), T("Leute lassen fernere Tiere in Ruhe, die niemanden angreifen; 0 wie im Spiel."), nullptr, {0,5,8,10,15,20,30,50}, T(" m")},
        {"darkSight",       Kind::Range,  T("Verstecken im Dunkeln"), T("Gegner und Zeugen sehen im Dunkeln weniger weit; 0 wie im Spiel."), nullptr, {0,25,50,75,100}, T(" %")},
        {"homeLights",      Kind::Switch, T("Licht im eigenen Haus"), T("Im eigenen Haus des Helden brennen nachts die Lampen, der Herd ab dem Abend.")},
        }},
      }},
    {"light", T("Licht, Feuer und Nacht"), T("Dunkelheit, Mond, Flammen und Fackeln."), {
      {T("Licht und Dunkelheit"), {
        {"nightBrightness", Kind::Range, T("Nachthelligkeit"), T("Licht in der Nacht: 200 % ist halb so viel wie im Spiel, weniger macht dunklere Nächte."), nullptr, steps(0,200,10), T(" %")},
        {"minBrightness",   Kind::Range, T("Mindesthelligkeit"), T("Dunkler werden Nächte und Keller nie; 0 lässt sie, wie sie sind."), nullptr, percent, T(" %")},
        {"darkCaves",       Kind::Range, T("Dunkle Höhlen"), T("Unter der Erde fällt das Licht von überall weg, Lampen und Feuer bleiben; 0 lässt es, wie es ist."), nullptr, percent, T(" %")},
        {"skyLight",        Kind::Switch, T("Berechnetes Himmelslicht"), T("Wie weit Tageslicht in Höhlen und Häuser reicht, wird je Welt berechnet, beim ersten Laden.")},
        {"moonPhases",   Kind::Switch, T("Mondphasen"), T("Der Mond nimmt zu und ab; schmaler Mond heißt dunklere Nacht.")},
        {"moonLight",    Kind::Range,  T("Mondlicht"), T("Stärke von Licht und Schatten des Mondes."), "moonPhases", steps(0,200,10), T(" %")},
        {"dayLength",    Kind::Range,  T("Tageslänge"), T("Stunden von Sonnenaufgang bis Sonnenuntergang."), nullptr, steps(8,16,1), T(" h")},
        {"duskLength",      Kind::Range, T("Dauer der Dämmerung"), T("Wie lange der Himmel zum Dunkel- und Hellwerden braucht; 100 % wie im Spiel."), nullptr, steps(100,300,25), T(" %")},
        }},
      {T("Feuer"), {
        {"realFire",        Kind::Range, T("Echtes Feuer"), T("Berechnete Flammen an Fackeln, Feuern und Kerzen: 0 Original, 1 Volumen, 2 Volumen und Strömung."), nullptr, {0,1,2}, T("")},
        {"flameLightSmall", Kind::Range, T("Kerzen und Lampen"), T("Wie hell Kerzen, Öllampen und Laternen leuchten."), nullptr, steps(0,300,10), T(" %")},
        {"flameLightLarge", Kind::Range, T("Fackeln und Feuer"), T("Wie hell Fackeln, Lagerfeuer und Herdfeuer leuchten."), nullptr, steps(0,300,10), T(" %")},
        {"campfiresRest",   Kind::Switch, T("Lagerfeuer ruhen tags"), T("Lagerfeuer ohne Kessel oder Spieß glimmen und rauchen bis Sonnenuntergang nur.")},
        {"lampsAtNight",    Kind::Switch, T("Laternen bei Nacht"), T("Lampen und Laternen im Freien brennen von Sonnenuntergang bis Sonnenaufgang, wie die Fackeln.")},
        {"lightReach",      Kind::Range, T("Reichweite Lampen"), T("Wie weit Kerzen, Öllampen und Laternen leuchten; weiter kostet etwas Leistung."), nullptr, steps(50,200,10), T(" %")},
        {"fireRadius",      Kind::Range, T("Feuer nur bei Leuten"), T("Feuer brennen nur, wenn jemand so nah ist; bei 0 brennen sie immer."), nullptr, {0,5,10,15,20,25,30,40,50,60,80,100}, T(" m")},
        {"fireDamage",      Kind::Switch, T("Feuer brennt"), T("Flammen verletzen den Helden und Kämpfende; Feuerschutz der Rüstung hilft.")},
        {"heatHaze",        Kind::Range, T("Hitzeflimmern"), T("Heiße Luft flimmert über Flammen, Lava und heißem Wüstenboden; 0 schaltet das ab."), nullptr, steps(0,200,10), T(" %")},
        }},
      {T("Fackeln bei Nacht"), {
        {"torchInFight",    Kind::Switch, T("Fackel im Kampf"), T("Mit einer Einhandwaffe bleibt die Fackel in der linken Hand.")},
        {"spellGlow",       Kind::Switch, T("Licht von Zaubern in der Hand"), T("Ein gezogener, leuchtender Zauber wirft etwas Licht, weniger als eine Fackel; ebenso Feuer- und Zauberpfeile.")},
        {"npcTorches",      Kind::Switch, T("Fackeln bei Nacht"), T("Wer draußen ist, trägt nachts eine Fackel.")},
        {"mageLight",       Kind::Switch, T("Licht der Magier und Paladine"), T("Sie halten den Lichtzauber statt der Fackel und wirken ihn vor einem Kampf im Dunkeln.")},
        {"npcTorchDawn",    Kind::Range,  T("Aus vor Aufgang"), T("So lange vor Sonnenaufgang werden die Fackeln weggesteckt."), nullptr, {0,30,45,60,75,90,120,180}, T(" min")},
        {"npcTorchDusk",    Kind::Range,  T("An nach Untergang"), T("So lange nach Sonnenuntergang werden Fackeln und Laternen angezündet."), nullptr, {0,15,30,45,60,75,90,120}, T(" min")},
        {"npcTorchShadowRadius", Kind::Range, T("Fackelschatten"), T("So nahe Fackeln werfen Schatten, fernere leuchten nur."), nullptr, {0,5,10,15,20,30,40,60}, T(" m")},
        {"npcTorchLightDistance", Kind::Range, T("Nicht am Licht"), T("So nah an einem Licht keine Fackel; bis 2,5-mal so weit tragen manche eine; 0: Lichter egal."), nullptr, {0,4,6,8,10,15,20,30}, T(" m")},
        {"lanternGlow",     Kind::Switch, T("Flammen in Laternen"), T("In brennenden Straßen- und Wandlaternen flackert eine kleine Flamme; das geschlossene Glas der Öllampen glüht.")},
        }},
      }},
    {"sky", T("Himmel und Wetter"), T("Sonne, Wolken und Wetter."), {
      {T("Dunst und Sonne"), {
        {"hazeStrength", Kind::Range,  T("Dunst in der Ferne"), T("Stärke des bläulichen Dunsts in der Ferne."), nullptr, steps(0,200,10), T(" %")},
        {"fogStrength",  Kind::Range,  T("Nebeldichte"), T("Dichte von Nebel und Regendunst; 0 für keinen."), nullptr, steps(0,200,10), T(" %")},
        {"groundFog",    Kind::Range,  T("Bodennebel"), T("Nebel in Senken am Morgen und nach Regen; 0 für keinen."), nullptr, steps(0,200,10), T(" %")},
        {"sunRays",      Kind::Range,  T("Sonnenstrahlen"), T("Lichtstrahlen durch Bäume, Türen und Lücken; 0 für keine."), nullptr, steps(0,300,25), T(" %")},
        {"sunRayStep",     Kind::Range,  T("Strahlenschritt"), T("Feineinstellung: Kleinere Werte bewegen die Strahlen flüssiger."), nullptr, steps(1,20,1), T("")},
        {"localFog",     Kind::Switch, T("Nebel bleibt am Ort"), T("Sumpfnebel liegt über dem Sumpf: von außen zu sehen, und hinaus keine verkürzte Sicht.")},
        }},
      {T("Wolken"), {
        {"cloudsFromSky",   Kind::Switch, T("Spielwolken"), T("Die Wolken bekommen ihre Form aus den Himmelsbildern des Spiels.")},
        {"clouds3d",        Kind::Switch, T("3D-Wolken"), T("Wolken mit Höhe und Tiefe, was Leistung kostet.")},
        {"cloudShadowExact",Kind::Switch, T("Genaue Schatten"), T("Schatten liegen dort, wo die sichtbaren 3D-Wolken stehen; kostet etwas Leistung."), "clouds3d"},
        {"cloudsCoarse",    Kind::Switch, T("Grobe Schritte"), T("Große Schritte durch leere Luft: schneller, dünne Schleier schwächer."), "clouds3d"},
        {"cloudsSkipHidden",Kind::Switch, T("Verdeckte sparen"), T("Wolken hinter dem Land seltener berechnen: schneller, Himmel leicht anders."), "clouds3d"},
        {"cloudSoft",    Kind::Range,  T("Weiche Wolken"), T("3D-Wolken mit weichen Rändern, weniger weiß und näher an der Himmelsfarbe; 0 für aus."), "clouds3d", steps(0,100,10), T(" %")},
        {"fleeceClouds", Kind::Range,  T("Schäfchenwolken"), T("Eine hohe Schicht vieler kleiner Wolken an manchen Tagen; 0 für keine."), nullptr, steps(0,100,10), T(" %")},
        {"lowClouds",    Kind::Range,  T("Tiefe Wolken"), T("Wolken über Tälern und am Horizont; 0 für keine."), nullptr, steps(0,200,10), T(" %")},
        }},
      {T("Wetterhäufigkeit"), {
        {"weatherPace",  Kind::Range,  T("Wettertempo"), T("Wie schnell Wolken aufziehen und Gewitter kommen und gehen."), nullptr, steps(10,200,10), T(" %")},
        {"weather",         Kind::Switch, T("Zufälliges Wetter"), T("Jeder Tag bringt sein eigenes Wetter nach den Anteilen darunter.")},
        {"weatherOvercast", Kind::Range,  T("Bedeckte Tage"), T("Anteil bewölkter Tage; alle sechs zusammen höchstens 100 %."),      "weather", percent, T(" %")},
        {"weatherRain",     Kind::Range,  T("Regentage"), T("Anteil der Regentage; alle sechs zusammen höchstens 100 %."),       "weather", percent, T(" %")},
        {"weatherStorm",    Kind::Range,  T("Gewittertage"), T("Anteil Gewittertage; alle sechs zusammen höchstens 100 %."),    "weather", percent, T(" %")},
        {"weatherGale",     Kind::Range,  T("Sturmtage"), T("Anteil Sturmtage; alle sechs zusammen höchstens 100 %."), "weather", percent, T(" %")},
        {"weatherApril",    Kind::Range,  T("Apriltage"), T("Anteil Apriltage mit Schauern; alle sechs zusammen höchstens 100 %."), "weather", percent, T(" %")},
        {"weatherFog",      Kind::Range,  T("Nebeltage"), T("Anteil Nebeltage; alle sechs zusammen höchstens 100 %."), "weather", percent, T(" %")},
        }},
      }},
    {"water", T("Wasser und Wind"), T("Wellen, Wind und nasses Land."), {
      {T("Wasser"), {
        {"waterCoast",   Kind::Switch, T("Küstenwellen"), T("Meereswellen laufen auf die Küste zu und brechen dort.")},
        {"waveSwim",  Kind::Switch, T("Wellen tragen"), T("Wellen schieben Schwimmende mit; braucht die Küstenwellen."), "waterCoast"},
        {"boatRocking",  Kind::Switch, T("Boote schaukeln"), T("Kleine Boote bewegen sich ein wenig mit dem Seegang, im Sturm mehr.")},
        {"seaStrength",  Kind::Range,  T("Seegang"), T("Wie stark Wetter und Dünung die Meereswellen erhöhen."), nullptr, steps(0,300,10), T(" %")},
        {"waterFoam",    Kind::Switch, T("Schaum"), T("Schaum am Ufer und auf hohen Wellen.")},
        {"waterRipples", Kind::Switch, T("Kräuselwellen"), T("Kleine Wellen auf dem Wasser.")},
        {"openSea",      Kind::Switch, T("Offenes Meer"), T("Hinter dem Rand einer Inselwelt geht das Meer bis zum Horizont weiter.")},
        }},
      {T("Wind und Nässe"), {
        {"windStrength", Kind::Range,  T("Windstärke"), T("Wie stark der Wind weht; 0 für Windstille."), nullptr, steps(0,200,10), T(" %")},
        {"windAllTrees", Kind::Switch, T("Alle Bäume im Sturm"), T("Im Sturm schwanken alle Bäume und Büsche, nicht nur manche.")},
        {"wetness",         Kind::Switch, T("Nasses Land"), T("Regen macht das Land dunkel und glänzend, mit Pfützen.")},
        {"wetnessStrength", Kind::Range,  T("Stärke der Nässe"), T("Wie dunkel und glänzend nasses Land wird und wie groß die Pfützen."), "wetness", steps(0,200,10), T(" %")},
        {"hailLayer",       Kind::Switch, T("Liegender Graupel"), T("Graupel bleibt als dünne weiße Schicht liegen, bis er schmilzt.")},
        {"footprints",      Kind::Switch, T("Spuren im Graupel"), T("Figuren und Tiere hinterlassen ihre Spuren im liegenden Graupel."), "hailLayer"},
        {"weatherSteps",    Kind::Switch, T("Schritte bei Wetter"), T("Schritte knirschen auf Graupel und Schnee und platschen in Pfützen und Matsch.")},
        {"steam",           Kind::Range,  T("Dampfendes Land"), T("Nasses Land dampft nachmittags in warmer Sonne; 0 für keinen Dampf."), nullptr, steps(0,200,10), T(" %")},
        }},
      }},
    {"landscape", T("Landschaft"), T("Ferne Lande, Wiesen, Fenster und Fels."), {
      {T("Ferne Lande"), {
        {"distantLands", Kind::Switch, T("Ferne Lande"), T("Khorinis, Minental und Jharkendar sind voneinander aus in der Ferne zu sehen.")},
        {"distantLandsBarrier", Kind::Switch, T("Nachbar als Sperre"), T("Wo ein Nachbarland dicht liegt (L'Hiver), steht es selbst da, hinter einer Klippe; eine unsichtbare Wand hält einen fern."), "distantLands"},
        {"distantLandsDetail", Kind::Range, T("Ferne Lande: Details"), T("0 gröber und kahl, 1 feiner und mit Bäumen."), "distantLands", {0,1}, T("")},
        {"farView",      Kind::Range,  T("Fernsicht"), T("Wie weit Land hinter der Sichtweite und die Nachbarlande in Umrissen zu sehen sind: 0 aus, 1 bis 4 für 1, 2, 4, 8 km, 5 alles."), nullptr, {0,1,2,3,4,5}, T("")},
        {"distantLandsHaze", Kind::Range, T("Ferne Lande: Dunst"), T("Mehr lässt nur die Umrisse."), "farView", steps(0,200,10), T(" %")},
        }},
      {T("Wiesen und Pflanzen"), {
        {"grassDensity",  Kind::Range,  T("Gras"), T("Dichtes Gras und Brennnesseln auf den Wiesen, von der Engine erzeugt; 0 für aus."), nullptr, steps(0,200,25), T(" %")},
        {"flowerDensity", Kind::Range,  T("Blumen"), T("Gänseblümchen, Mohn, Kornblumen, Butterblumen, Glockenblumen, Klee, Schafgarbe, Löwenzahn und mehr auf den Wiesen; 0 für aus."), nullptr, steps(0,200,25), T(" %")},
        {"grassDistance", Kind::Range,  T("Sichtweite des Grases"), T("Wie weit dieses Gras und die Blumen gezeichnet werden; weiter kostet etwas Leistung."), nullptr, steps(20,100,10), T(" m")},
        {"grassThinning", Kind::Range,  T("Ausdünnung fern"), T("Weniger Pflanzen in der Ferne, dafür breiter gezeichnet: mehr ist schneller. 100 % ist üblich, 0 ohne."), nullptr, steps(0,300,25), T(" %")},
        {"grassBend",    Kind::Switch, T("Gras weicht aus"), T("Gras und Büsche biegen sich vor Figuren zur Seite.")},
        }},
      {T("Fenster"), {
        {"realWindows",     Kind::Switch, T("Echte Fenster"), T("Aufgemalte Fenster bekommen Zimmer und leuchten nachts.")},
        {"realWindowsMode", Kind::Range, T("Fensterart"), T("0 gerechnet, 1 Loch mit Scheibe; gilt ab dem nächsten Laden."), "realWindows", {0,1}, T("")},
        {"innerWindows",    Kind::Switch, T("Fenster auch innen"), T("Räume bekommen ein Fenster, wo nur die Fassade eines hat; braucht Raytracing."), "realWindows"},
        {"windowRange",     Kind::Range, T("Sichtweite der Fenster"), T("Wie weit Fenster ihre Zimmer zeigen; dahinter leuchten bewohnte nur."), "realWindows", steps(50,300,10), T(" m")},
        {"stainedGlass",    Kind::Range, T("Buntglas"), T("Kirchenfenster von Mods leuchten farbig in den Raum; 0 für keine."), nullptr, steps(0,200,10), T(" %")},
        }},
      {T("Relief und Fels"), {
        {"bumpMapping", Kind::Switch, T("Relief auf Texturen"), T("Wände und Boden bekommen Tiefe aus ihren Texturen.")},
        {"normalMaps", Kind::Switch, T("Normalmaps"), T("Mehr Details im Licht; braucht ein Texturpaket mit Normalmaps.")},
        {"normalMapStrength", Kind::Range, T("Relieftiefe"), T("Wie tief die Normalmaps wirken."), "normalMaps", steps(0,200,10), T(" %")},
        {"rimBackFaces",    Kind::Switch, T("Fels von hinten"), T("Dünner Fels zeigt von hinten Fels statt Himmel; gilt ab dem nächsten Laden.")},
        {"fixSmearedTextures", Kind::Switch, T("Keine Textur-Streifen"), T("Fels, über den das Level eine Textur zu Streifen zieht, bekommt sie neu aufgelegt; gilt ab dem nächsten Laden.")},
        {"rimSlopes",       Kind::Switch, T("Ergänzte Hänge"), T("Hänge unter offenen Kanten ferner Berge; gilt ab dem nächsten Laden.")},
        }},
      }},
    {"graphics", T("Bild und Leistung"), T("Zusätzliche Bildeffekte. Auflösung, Schatten und Kantenglättung stehen im Grafikmenü des Spiels."), {
      {T("Bild und Leistung"), {
        {"drawDistance", Kind::Range,  T("Sichtweite"), T("Wie weit die Welt gezeichnet wird, gemessen am Original."), nullptr, steps(100,600,50), T(" %")},
        {"bloom",         Kind::Switch, T("Leuchten (Bloom)"), T("Helle Flächen leuchten.")},
        {"bloomStrength", Kind::Range,  T("Leuchtstärke"), T("So stark leuchten helle Flächen."), "bloom", percent, T(" %")},
        {"dof",         Kind::Switch, T("Tiefenschärfe"), T("Unscharfer Hintergrund in Gesprächen und Zwischensequenzen.")},
        {"dofGameplay", Kind::Switch, T("Auch beim Spielen"), T("Zeichnet auch beim Spielen die Ferne unscharf."), "dof"},
        {"dofStrength", Kind::Range,  T("Unschärfe"), T("Wie stark die Unschärfe ist."), "dof", percent, T(" %")},
        {"sharpen",         Kind::Switch, T("Nachschärfen"), T("Schärft das Bild nach, aber nicht zusammen mit TAA, FSR oder DLSS.")},
        {"sharpenStrength", Kind::Range,  T("Schärfe"), T("So stark wird das Bild nachgeschärft."), "sharpen", percent, T(" %")},
        {"smoothTextures",  Kind::Switch, T("Texturen glätten"), T("Wände und Boden aus der Nähe ohne Klötze, dafür mit feinem Korn.")},
        }},
      {T("Schatten in der Ferne"), {
        {"lampShadowRange", Kind::Range, T("Lampenschatten"), T("So nahe Lampen und Feuer werfen Schatten, fernere leuchten nur. Weiter kostet Leistung."), nullptr, {20,30,40,60,80,100,150,200,300}, T(" m")},
        {"sunShadowRange",  Kind::Range, T("Sonnenschatten kleiner Dinge"), T("Weiter weg werfen nur Land, Häuser und Großes Sonnenschatten. Weiter kostet Leistung."), nullptr, steps(100,1000,100), T(" m")},
        }},
      }},
    };
  return ret;
  }

const QVector<OriginalGroup>& Options::originals() {
  static const QVector<OriginalGroup> ret = {
    {T("Spiel"), {
      {"GAME", "subTitles", T("Untertitel"),
       Form::Switch, "1", false,
       T("Gesprochenes als Text einblenden.")},
      {"GAME", "subTitlesPlayer", T("Untertitel des Helden"),
       Form::Switch, "1", false,
       T("Auch was der Held sagt.")},
      {"GAME", "animatedWindows", T("Animierte Fenster"),
       Form::Switch, "1", false,
       T("Gesprächsfenster fahren ein und aus.")},
      {"GAME", "highlightMeleeFocus", T("Kampf-Fokus"),
       Form::Choice, "0", false,
       T("Rahmen um den anvisierten Gegner."), {{"0", T("kein")}, {"1", T("Quadrat")}}},
      {"GAME", "useGothic1Controls", T("Gothic-1-Steuerung"),
       Form::Switch, "0", true,
       T("Alte Steuerung im Kampf.")},
      {"GAME", "camLookaroundInverse", T("Umschau umkehren"),
       Form::Switch, "0", false,
       T("Kamera senkrecht umgekehrt.")},
      {"GAME", "enableMouse", T("Maus"),
       Form::Switch, "1", true,
       T("Maussteuerung.")},
      {"GAME", "mouseSensitivity", T("Maus Empfindlichk."),
       Form::Percent, "0.5", false,
       T("Wie weit die Maus dreht.")},
      {"GAME", "useQuickSaveKeys", T("Tasten zum Schnellspeichern"),
       Form::Switch, "1", true,
       T("Schnellspeichern und Schnellladen.")},
      {"GAME", "usePotionKeys", T("Tasten für Tränke"),
       Form::Switch, "1", false,
       T("Heiltrank und Manatrank auf eigener Taste.")},
      }},
    {T("Grafik"), {
      {"ENGINE", "zWindEnabled", T("Objekt Wind"),
       Form::Switch, "0", false,
       T("Bäume und Büsche bewegen sich im Wind.")},
      {"ENGINE", "zEnvMappingEnabled", T("Glanzeffekte"),
       Form::Switch, "1", false,
       T("Spiegelungen auf Wasser und Nässe.")},
      {"RENDERER_D3D", "zFogRadial", T("Radialnebel"),
       Form::Switch, "1", false,
       T("Nebel mit Schatten und Sonnenstrahlen.")},
      }},
    {T("Video"), {
      {"INTERNAL", "vidResIndex", T("Auflösung"),
       Form::Choice, "0", true,
       T("Auflösung, in der die Welt berechnet wird."), {{"0", T("100 %")}, {"1", T("75 %")}, {"2", T("50 %")}}},
      {"ENGINE", "zMaxFPS", T("Bildrate begrenzen"),
       Form::Number, "0", false,
       T("0: keine Grenze. FPS_Limit in der SystemPack.ini geht vor."), {}, 240, T(" FPS")},
      {"VIDEO", "zVidBrightness", T("Helligkeit"),
       Form::Percent, "0.5", false,
       T("50 % ist unverändert.")},
      {"VIDEO", "zVidContrast", T("Kontrast"),
       Form::Percent, "0.5", false,
       T("50 % ist unverändert.")},
      {"VIDEO", "zVidGamma", T("Gamma"),
       Form::Percent, "0.5", false,
       T("50 % ist unverändert.")},
      {"GAME", "scaleVideos", T("Videos"),
       Form::Choice, "1", false,
       T("Filme des Spiels abspielen."), {{"1", T("an")}, {"-1", T("aus")}}},
      }},
    {T("Audio"), {
      {"SOUND", "soundEnabled", T("Soundeffekte und Sprache"),
       Form::Switch, "1", false,
       ""},
      {"SOUND", "soundVolume", T("Sound-Lautst."),
       Form::Percent, "0.5", false,
       T("Soundeffekte und Sprachausgabe.")},
      {"SOUND", "musicEnabled", T("Musik"),
       Form::Switch, "1", false,
       T("Hintergrundmusik.")},
      {"SOUND", "musicVolume", T("Musik-Lautst."),
       Form::Percent, "0.5", false,
       ""},
      {"INTERNAL", "soundProviderIndex", T("Soundprovider"),
       Form::Choice, "1", true,
       T("Womit die Musik gespielt wird."), {{"0", T("OpenGothic")}, {"1", T("GothicKit")}}},
      }},
    };
  return ret;
  }

QString Options::id(const Original& opt) {
  return QString("%1.%2").arg(QLatin1String(opt.section),QLatin1String(opt.key));
  }

bool Options::isPatch(const QString& key) {
  for(auto& i:patches())
    if(key==QLatin1String(i.key))
      return true;
  return false;
  }

QString Options::section(const QString& key) {
  static const QStringList engine = {"bumpMapping", "waterRipples", "waterFoam", "waterCoast", "waveSwim", "giMethod",
                                     "zCloudShadowScale"};
  if(key=="invMaxColumns")
    return "GAME";
  return engine.contains(key) ? "ENGINE" : "PATCHES";
  }

const Option* Options::find(const QString& key) {
  for(auto& page:pages())
    for(auto& group:page.groups)
      for(auto& opt:group.options)
        if(key==QLatin1String(opt.key))
          return &opt;
  return nullptr;
  }

QString Options::text(const char* source) {
  return QCoreApplication::translate("Options",source);
  }
