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
    {"advInventory",   true },
    {"itemPreview",    true },
    {"orderedLog",     true },
    {"stats",          true },
    {"itemLocator",    true },
    {"itemLocatorLoot",false},
    {"compass",        true },
    {"autosave",       true },
    {"smoothCollision",false},
    {"freeAimAll",     false},
    {"moonPhases",     true },
    {"noFriendlyFire", true },
    {"pickLockHelper", true },
    {"speedFreak",     true },
    {"attackBuffer",   true },
    {"splash",         false},
    {"bloom",          false},
    {"dof",            false},
    {"dofGameplay",    false},
    {"sharpen",        false},
    {"weather",        false},
    {"bumpMapping",    false},
    {"waterRipples",   true },
    {"waterFoam",      true },
    {"waterCoast",     true },
    {"waveSwim",       false},
    {"clouds3d",       false},
    {"cloudsFromSky",  true },
    {"normalMaps",     true },
    {"windAllTrees",   false},
    {"grassBend",      true },
    {"wetness",        true },
    {"hailLayer",      true },
    {"realWindows",    false},
    {"smoothAnims",    true },
    {"footIk",         true },
    {"moveLean",       true },
    {"lookAtPeople",   true },
    };
  return ret;
  }

const QVector<Default>& Options::values() {
  static const QVector<Default> ret = {
    {"diveAngle",            65      },
    {"sprintStrength",       40      },
    {"logColor",             "FFC040"},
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
    {"lowClouds",            100     },
    {"groundFog",            100     },
    {"drawDistance",         300     },
    {"dayLength",             14     },
    {"moonLight",            100     },
    {"weatherPace",           50     },
    {"windStrength",         100     },
    {"wetnessStrength",      100     },
    {"flameLightSmall",      100     },
    {"flameLightLarge",      100     },
    {"fireRadius",           0       },
    {"heatHaze",             100     },
    {"stainedGlass",         100     },
    {"minBrightness",        0       },
    {"nightBrightness",      100     },
    {"interfaceSize",        100     },
    {"inventoryScale",       100     },
    {"invMaxColumns",        5       },
    {"itemPreviewSize",      50      },
    };
  return ret;
  }

const QVector<PatchFiles>& Options::patchFiles() {
  static const QVector<PatchFiles> ret = {
    {"sprint",  {"330"}       },
    {"stats",   {"361", "625"}},
    {"compass", {"357"}       },
    };
  return ret;
  }

const QVector<Page>& Options::pages() {
  static const auto percent = steps(0,100,5);

  static const QVector<Page> ret = {
    {"display", T("Anzeige"), T("Was zusätzlich im Bild steht."), {
      {T("Bildschirm"), {
        {"interfaceSize", Kind::Range, T("Oberflächengröße"),  T("Größe von Menüs, Logbuch, Inventar, Dialogen und Anzeigen, soweit auf dem Bildschirm Platz ist."), nullptr, steps(70,250,10), T(" %")},
        {"xpBar",       Kind::Switch, T("Erfahrungsleiste"),   T("Zeigt oben rechts die Erfahrung bis zur nächsten Stufe.")},
        {"stats",       Kind::Switch, T("Werte anzeigen"),     T("Uhrzeit, Lernpunkte, Erfahrung, Gold und Munition immer im Bild.")},
        {"compass",     Kind::Switch, T("Kompass"),            T("Kompass oben rechts.")},
        {"itemLocator", Kind::Switch, T("Gegenstände finden"), T("Taste V halten: Gegenstände in der Nähe werden markiert.")},
        {"itemLocatorLoot", Kind::Switch, T("Auch Truhen und Leichen"), T("Markiert beim Halten von V auch Truhen und Leichen mit Beute."), "itemLocator"},
        }},
      {T("Questlog"), {
        {"orderedLog",  Kind::Switch, T("Questlog sortieren"), T("Quests mit neuen Einträgen stehen oben und sind farbig.")},
        {"logColor",    Kind::Color,  T("Farbe für Neues"),    T("Farbe der Quests mit neuen Einträgen."), "orderedLog"},
        }},
      }},
    {"comfort", T("Komfort"), T("Weniger Handgriffe beim Spielen."), {
      {T("Beute und Inventar"), {
        {"quickLoot",      Kind::Switch, T("Quickloot"),          T("Taste G nimmt alles aus der Leiche oder offenen Truhe im Fokus.")},
        {"quickLootItems", Kind::Switch, T("Auch lose Gegenstände"), T("Nimmt auch mit, was herumliegt. Besitzer bemerken Diebstahl."), "quickLoot"},
        {"quickLootNoTheft",Kind::Switch,T("Fremdes liegen lassen"),  T("Lose Gegenstände, die jemandem gehören, werden nicht eingesammelt."), "quickLootItems"},
        {"quickLootMouse", Kind::Switch, T("Rechte Maustaste"),      T("Plündert auch mit der rechten Maustaste, bei weggesteckter Waffe."), "quickLoot"},
        {"advInventory",   Kind::Switch, T("Inventar-Reiter"),    T("Reiter mit Q und E, Suche mit F, eigener Bestand beim Handel.")},
        {"inventoryScale", Kind::Range,  T("Inventargröße"),      T("Größe von Feldern, Reitern und Texten, soweit auf dem Bildschirm Platz ist."), nullptr, steps(70,200,10), T(" %")},
        {"invMaxColumns",  Kind::Range,  T("Inventarspalten"),    T("So viele Gegenstände stehen nebeneinander, soweit Platz ist."), nullptr, steps(3,15,1)},
        {"itemPreview",    Kind::Switch, T("Großes Bild"),        T("Der gewählte Gegenstand dreht sich groß im Vordergrund.")},
        {"itemPreviewSize",Kind::Range,  T("Größe des Bildes"),   T("Anteil an der Bildschirmhöhe, soweit Platz ist."), "itemPreview", steps(20,90,5), T(" %")},
        {"pickLockHelper", Kind::Switch, T("Schlossknack-Hilfe"), T("Zeigt die bisher passenden Drehungen am Schloss.")},
        }},
      {T("Speichern"), {
        {"autosave",        Kind::Switch, T("Automatisch speichern"), T("Speichert von selbst, nie in Kämpfen und Gesprächen. Eigene Spielstände neben den gewöhnlichen.")},
        {"autosaveMinutes", Kind::Range,  T("Zeitabstand"),           T("Zeit zwischen zwei automatischen Spielständen."), "autosave", {1,2,3,5,10,15,20,30,45,60}, T(" min")},
        {"autosaveSlots",   Kind::Range,  T("Anzahl Spielstände"),    T("So viele bleiben erhalten, der älteste wird überschrieben."), "autosave", steps(1,10,1)},
        {"autosaveEvents",  Kind::Switch, T("Auch nach Quests"),      T("Speichert auch nach gelösten Quests und bei neuen Kapiteln."), "autosave"},
        }},
      {T("Zeit"), {
        {"speedFreak",           Kind::Switch, T("Zeitraffer"),          T("Taste Y schaltet die schnellere Spielgeschwindigkeit an und aus.")},
        {"speedFreakMultiplier", Kind::Range,  T("Tempo im Zeitraffer"), T("So viel Mal schneller als normal."), "speedFreak", steps(2,10,1), T("-fach")},
        }},
      }},
    {"play", T("Spiel"), T("Rennen, Kämpfen und Schwimmen."), {
      {T("Rennen"), {
        {"sprint",         Kind::Switch, T("Dauerhaftes Rennen"), T("Rechte Umschalttaste halten: schneller laufen, Begleiter halten mit.")},
        {"sprintStrength", Kind::Range,  T("Stärke zum Rennen"),  T("So viel Stärke braucht der Held zum Rennen."), "sprint", steps(0,200,10)},
        }},
      {T("Kampf"), {
        {"smoothCollision",Kind::Switch,T("An Kanten abrollen"), T("Der Held gleitet an Wänden und um Ecken, statt hängenzubleiben.")},
        {"freeAimAll",     Kind::Switch, T("Freies Zielen"),   T("Bogen und Armbrust: Kamera über der Schulter und Fadenkreuz, der Pfeil fliegt dorthin.")},
        {"noFriendlyFire", Kind::Switch, T("Freunde schonen"), T("Der Held verletzt keine Freunde und Begleiter, außer sie greifen an.")},
        {"attackBuffer",   Kind::Switch, T("Schläge merken"),  T("Ein Schlag, gedrückt beim Taumeln oder Parieren, folgt sofort danach.")},
        {"aimSpread",      Kind::Range,  T("Streuung beim Zielen"), T("Freies Zielen ohne Mod: der Kreis ums Fadenkreuz, mit Talent kleiner."), nullptr, steps(0,300,10), T(" %")},
        {"meleeReach",     Kind::Range,  T("Zusätzliche Hiebweite"), T("So viel weiter reichen die Hiebe des Helden. 0 wie vorher."), nullptr, steps(0,80,10), T(" cm")},
        {"splash",         Kind::Switch, T("Rundumhiebe"),     T("Schwert- und Axthiebe treffen mehrere Gegner. Ändert die Spielbalance.")},
        {"splashEnemies",  Kind::Range,  T("Weitere Gegner"),  T("So viele weitere Gegner trifft ein Hieb."), "splash", steps(1,10,1)},
        {"splashDistance", Kind::Range,  T("Hieb-Reichweite"), T("So weit dürfen die weiteren Gegner entfernt sein."), "splash", steps(100,600,50), T(" cm")},
        }},
      {T("Schwimmen"), {
        {"diveAngle", Kind::Range,  T("Winkel zum Tauchen"), T("Der Held taucht, wenn der Blick steiler nach unten geht."), nullptr, steps(20,85,5), T("°")},
        {"waveSwim",  Kind::Switch, T("Wellen tragen"),      T("Mit den Wellen schwimmt es sich schneller, gegen sie langsamer."), "waterCoast"},
        }},
      }},
    {"graphics", T("Grafik"), T("Zusätzliche Bildeffekte. Auflösung, Schatten und Kantenglättung stehen im Grafikmenü des Spiels."), {
      {T("Licht"), {
        {"drawDistance", Kind::Range,  T("Sichtweite"), T("Wie weit Welt und Objekte gezeichnet werden, gemessen an der Grenze des Spiels."), nullptr, steps(100,500,50), T(" %")},
        {"bloom",         Kind::Switch, T("Leuchten (Bloom)"), T("Helle Flächen leuchten.")},
        {"bloomStrength", Kind::Range,  T("Leuchtstärke"),     T("So stark leuchten helle Flächen."), "bloom", percent, T(" %")},
        {"flameLightSmall", Kind::Range, T("Kerzen und Lampen"), T("So hell beleuchten Kerzen, Öllampen und Laternen ihre Umgebung."), nullptr, steps(0,300,10), T(" %")},
        {"flameLightLarge", Kind::Range, T("Fackeln und Feuer"), T("So hell beleuchten Fackeln, Lagerfeuer und Herdfeuer ihre Umgebung."), nullptr, steps(0,300,10), T(" %")},
        {"fireRadius",      Kind::Range, T("Feuer nur bei Leuten"), T("Lagerfeuer, Fackeln und Kerzen brennen nur, wenn ein Mensch, Ork oder Goblin so nah ist. 0: Feuer brennen immer."), nullptr, {0,5,10,15,20,25,30,40,50,60,80,100}, T(" m")},
        {"heatHaze",        Kind::Range, T("Hitzeflimmern"), T("Heiße Luft flimmert über Feuern, Fackeln, Kerzen, Lava und den Flammen von Zaubern und neigt sich mit dem Wind. 0 für keins."), nullptr, steps(0,200,10), T(" %")},
        {"stainedGlass",    Kind::Range, T("Buntglas"), T("Kirchenfenster von Mods leuchten, als stünde Licht dahinter, und werfen ihre Farben auf Boden und Wände. 0 für keine."), nullptr, steps(0,200,10), T(" %")},
        {"realWindows",     Kind::Switch, T("Echte Fenster"), T("Aufgemalte Fenster bekommen ein Zimmer hinter der Scheibe, spiegeln den Himmel und leuchten nachts, wo jemand zu Hause ist.")},
        {"nightBrightness", Kind::Range, T("Nachthelligkeit"), T("Das Umgebungslicht bei Nacht. 100 % wie im Spiel, weniger für dunklere Nächte."), nullptr, steps(0,200,10), T(" %")},
        {"minBrightness",   Kind::Range, T("Mindesthelligkeit"), T("Dunkler werden Nächte und Keller nie. 0 lässt sie, wie sie sind."), nullptr, percent, T(" %")},
        }},
      {T("Figuren"), {
        {"smoothAnims",    Kind::Switch, T("Weiche Bewegungen"), T("Übergänge zwischen Animationen laufen weich ineinander.")},
        {"footIk",         Kind::Switch, T("Füße auf dem Boden"), T("Füße stehen auf Treppen und Hängen, statt zu schweben oder zu versinken.")},
        {"moveLean",       Kind::Switch, T("Körpergewicht"), T("Figuren legen sich in Kurven und beim Anlaufen und Bremsen ins Zeug.")},
        {"lookAtPeople",   Kind::Switch, T("Blicke"), T("Kopf und Oberkörper wenden sich Sprechenden oder dem Helden in der Nähe zu.")},
        }},
      {T("Kamera"), {
        {"dof",         Kind::Switch, T("Tiefenschärfe"),      T("Unscharfer Hintergrund in Gesprächen und Zwischensequenzen.")},
        {"dofGameplay", Kind::Switch, T("Auch beim Spielen"),  T("Unscharfe Ferne auch beim Spielen."), "dof"},
        {"dofStrength", Kind::Range,  T("Unschärfe"),          T("So stark ist die Unschärfe."), "dof", percent, T(" %")},
        }},
      {T("Bildschärfe"), {
        {"sharpen",         Kind::Switch, T("Nachschärfen"), T("Schärft das Bild nach. Wirkt nicht mit TAA, FSR und DLSS.")},
        {"sharpenStrength", Kind::Range,  T("Schärfe"),      T("So stark wird das Bild nachgeschärft."), "sharpen", percent, T(" %")},
        }},
      {T("Oberflächen"), {
        {"bumpMapping", Kind::Switch, T("Relief auf Texturen"), T("Wände und Boden bekommen Tiefe aus ihren Texturen.")},
        {"normalMaps", Kind::Switch, T("Normalmaps"), T("Oberflächen fangen das Licht mit Details. Braucht ein Texturpaket mit Normalmaps.")},
        {"normalMapStrength", Kind::Range, T("Stärke der Normalmaps"), T("Wie tief die Normalmaps des Texturpakets wirken."), "normalMaps", steps(0,200,10), T(" %")},
        }},
      }},
    {"water", T("Wasser & Wetter"), T("Wellen, Schaum, Regen, Gewitter und Nebel."), {
      {T("Wasser"), {
        {"waterRipples", Kind::Switch, T("Kräuselwellen"), T("Kleine Wellen auf dem Wasser.")},
        {"waterFoam",    Kind::Switch, T("Schaum"),        T("Schaum am Ufer und auf hohen Wellen.")},
        {"waterCoast",   Kind::Switch, T("Küstenwellen"),  T("Meereswellen laufen auf die Küste zu und brechen dort.")},
        {"dayLength",    Kind::Range,  T("Tageslänge"), T("Stunden von Sonnenaufgang bis -untergang, die Mitte liegt um 13 Uhr."), nullptr, steps(8,16,1), T(" h")},
        {"moonPhases",   Kind::Switch, T("Mondphasen"), T("Der Mond nimmt zu und ab, geht auf und unter; ohne ihn sind die Nächte dunkler.")},
        {"moonLight",    Kind::Range,  T("Mondlicht"), T("Licht und Schatten des Mondes in der Nacht, braucht die Mondphasen."), nullptr, steps(0,200,10), T(" %")},
        {"hazeStrength", Kind::Range,  T("Dunst in der Ferne"), T("Stärke der bläulichen Verschleierung weit weg. Nebelwetter bleibt."), nullptr, steps(0,200,10), T(" %")},
        {"sunRays",      Kind::Range,  T("Sonnenstrahlen"), T("Lichtstrahlen in der Luft durch Baumkronen, Türen und Felslücken, nachts schwach vom Mond. 0 für keine."), nullptr, steps(0,300,25), T(" %")},
        {"sunRayStep",     Kind::Range,  T("Schritte der Sonnenstrahlen"), T("Wie weit die Sonne wandert, bis die Strahlen folgen, in 1/100 Grad. Klein ist flüssiger."), nullptr, steps(1,20,1), T("")},
        {"fogStrength",  Kind::Range,  T("Nebeldichte"), T("Dichte von Nebel und Regendunst, 0 für keinen."), nullptr, steps(0,200,10), T(" %")},
        {"lowClouds",    Kind::Range,  T("Tiefe Wolken"), T("Wolken, die über Täler und am Horizont entlangziehen, 0 für keine."), nullptr, steps(0,200,10), T(" %")},
        {"groundFog",    Kind::Range,  T("Bodennebel"), T("Nebel in Senken am Morgen, nach Regen und bei Nebelwetter, 0 für keinen."), nullptr, steps(0,200,10), T(" %")},
        {"windAllTrees", Kind::Switch, T("Alle Bäume im Sturm"), T("Im Sturm schwanken auch Bäume und Büsche, die sonst stillstehen.")},
        {"grassBend",    Kind::Switch, T("Gras weicht aus"), T("Gras und Büsche biegen sich vor Figuren zur Seite, die hindurchgehen.")},
        {"wetness",         Kind::Switch, T("Nasses Land"),      T("Regen macht das Land dunkel und glänzend, mit Pfützen. Nicht unter Dächern.")},
        {"wetnessStrength", Kind::Range,  T("Stärke der Nässe"), T("Wie dunkel und glänzend nasses Land wird und wie groß die Pfützen."), "wetness", steps(0,200,10), T(" %")},
        {"hailLayer",       Kind::Switch, T("Liegender Graupel"), T("Graupel aus Aprilschauern bleibt als dünne weiße Schicht auf Boden und Dächern liegen, bis er schmilzt.")},
        {"weatherPace",  Kind::Range,  T("Wettertempo"), T("Wie schnell Wolken aufziehen und Gewitter kommen und gehen."), nullptr, steps(10,200,10), T(" %")},
        {"seaStrength",  Kind::Range,  T("Seegang"),       T("Höhe der Meereswellen, samt Wetter und Dünung."), nullptr, steps(0,200,10), T(" %")},
        {"windStrength", Kind::Range,  T("Windstärke"),    T("Wie stark der Wind des Wetters weht, 0 für Windstille."), nullptr, steps(0,200,10), T(" %")},
        }},
      {T("Wetter"), {
        {"weather",         Kind::Switch, T("Zufälliges Wetter"), T("Jeder Tag bringt sein eigenes Wetter, mit den Anteilen darunter.")},
        {"weatherOvercast", Kind::Range,  T("Bedeckte Tage"),     T("Tage mit Wolken."),      "weather", percent, T(" %")},
        {"weatherRain",     Kind::Range,  T("Regentage"),         T("Tage mit Regen."),       "weather", percent, T(" %")},
        {"weatherStorm",    Kind::Range,  T("Gewittertage"),      T("Tage mit Gewitter."),    "weather", percent, T(" %")},
        {"weatherFog",      Kind::Range,  T("Nebeltage"),         T("Tage mit Morgennebel."), "weather", percent, T(" %")},
        {"weatherGale",     Kind::Range,  T("Sturmtage"),         T("Tage mit Sturm, ohne Gewitter."), "weather", percent, T(" %")},
        {"weatherApril",    Kind::Range,  T("Apriltage"),         T("Tage mit Aprilwetter: kurze Schauer, Sonne und Regenbogen."), "weather", percent, T(" %")},
        {"cloudsFromSky",   Kind::Switch, T("Wolken aus dem Spiel"), T("Die Wolken nehmen ihre Form aus den Himmelsbildern des Spiels. Aus: berechnete Wolken.")},
        {"clouds3d",        Kind::Switch, T("3D-Wolken"),         T("Wolken mit Höhe und Tiefe statt einer flachen Decke. Kostet Rechenzeit.")},
        }},
      }},
    };
  return ret;
  }

bool Options::isPatch(const QString& key) {
  for(auto& i:patches())
    if(key==QLatin1String(i.key))
      return true;
  return false;
  }

QString Options::section(const QString& key) {
  static const QStringList engine = {"bumpMapping", "waterRipples", "waterFoam", "waterCoast", "waveSwim", "giMethod"};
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
