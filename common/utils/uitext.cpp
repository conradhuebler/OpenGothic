#include "uitext.h"

#include <Tempest/Log>
#include <zenkit/DaedalusScript.hh>

#include <string>
#include <unordered_map>

using namespace Tempest;

namespace {

struct Entry {
  const char* en;
  const char* de;
  const char* pl;
  const char* ru;
  };

// UTF-8 here; converted to the game's code page once the language is known
const Entry entries[] = {
  {"Menu",            "Menü",              "Menu",                   "Меню"},
  {"Back",            "Zurück",            "Wstecz",                 "Назад"},
  {"Hold: System",    "Halten: System",    "Przytrzymaj: system",    "Удерж.: система"},
  {"Inventory",       "Inventar",          "Ekwipunek",              "Инвентарь"},
  {"Hold: Character", "Halten: Charakter", "Przytrzymaj: postać",    "Удерж.: персонаж"},
  {"Jump",            "Springen",          "Skok",                   "Прыжок"},
  {"Sheathe",         "Wegstecken",        "Schowaj",                "Убрать"},
  {"Draw",            "Ziehen",            "Dobądź",                 "Достать"},
  {"Turn back",       "Zurückverwandeln",  "Powrót do postaci",      "Превратиться обратно"},
  {"Transform",       "Verwandeln",        "Przemiana",              "Превращение"},
  {"Hold: Equipment", "Halten: Ausrüstung","Przytrzymaj: ekwipunek", "Удерж.: снаряжение"},
  {"Block",           "Blocken",           "Blok",                   "Блок"},
  {"Bow",             "Bogen",             "Łuk",                    "Лук"},
  {"Quicksave",       "Schnellspeichern",  "Szybki zapis",           "Сохранить"},
  {"Quickload",       "Schnellladen",      "Szybkie wczytanie",      "Загрузить"},
  {"Health",          "Heilung",           "Zdrowie",                "Здоровье"},
  {"Mana",            "Mana",              "Mana",                   "Мана"},
  {"Strafe left",     "Seitwärts links",   "Krok w lewo",            "Шаг влево"},
  {"Strafe right",    "Seitwärts rechts",  "Krok w prawo",           "Шаг вправо"},
  {"Accept",          "Annehmen",          "Akceptuj",               "Принять"},
  {"Action",          "Aktion",            "Akcja",                  "Действие"},
  {"Attack",          "Angriff",           "Atak",                   "Атака"},
  {"Use",             "Benutzen",          "Użyj",                   "Использовать"},

  {"FPS: On",                 "FPS: an",                 "FPS: wł.",                "FPS: вкл"},
  {"FPS: Off",                "FPS: aus",                "FPS: wył.",               "FPS: выкл"},
  {"Gamepad controls\nOn",    "Gamepad-Hilfe\nan",       "Pomoc pada\nwł.",         "Схема геймпада\nвкл"},
  {"Gamepad controls\nOff",   "Gamepad-Hilfe\naus",      "Pomoc pada\nwył.",        "Схема геймпада\nвыкл"},
  {"HUD\nCentered",           "HUD\nzentriert",          "HUD\nna środku",          "Интерфейс\nпо центру"},
  {"HUD\nClassic",            "HUD\nklassisch",          "HUD\nklasyczny",          "Интерфейс\nклассика"},
  {"Vibration\nOn",           "Vibration\nan",           "Wibracje\nwł.",           "Вибрация\nвкл"},
  {"Vibration\nOff",          "Vibration\naus",          "Wibracje\nwył.",          "Вибрация\nвыкл"},
  {"Auto lock\nOn",           "Auto-Fixierung\nan",      "Auto namierzanie\nwł.",   "Автозахват\nвкл"},
  {"Auto lock\nOff",          "Auto-Fixierung\naus",     "Auto namierzanie\nwył.",  "Автозахват\nвыкл"},
  {"Damage numbers\nOn",      "Schadenszahlen\nan",      "Liczby obrażeń\nwł.",     "Числа урона\nвкл"},
  {"Damage numbers\nOff",     "Schadenszahlen\naus",     "Liczby obrażeń\nwył.",    "Числа урона\nвыкл"},
  {"Stats",                   "Werte",                   "Statystyki",              "Атрибуты"},
  {"Journal",                 "Tagebuch",                "Dziennik",                "Дневник"},
  {"Selected",                "Gewählt",                 "Wybrano",                 "Выбрано"},
  {"Cancel",                  "Abbrechen",               "Anuluj",                  "Отмена"},
  {"Edit HUD",                "HUD bearbeiten",          "Edytuj HUD",              "Настроить HUD"},
  {"Done",                    "Fertig",                  "Gotowe",                  "Готово"},
  {"Reset",                   "Zurücksetzen",            "Przywróć",                "Сбросить"},
  {"Drag to move, tap or pinch to resize, hold to show or hide",
   "Ziehen zum Verschieben, Tippen oder Zoomen für die Größe, Halten zum Ein- oder Ausblenden",
   "Przeciągnij, aby przesunąć, stuknij lub uszczypnij, aby zmienić rozmiar, przytrzymaj, aby pokazać lub ukryć",
   "Перетащите, чтобы сдвинуть, нажмите или сведите пальцы для размера, удерживайте, чтобы показать или скрыть"},
  {"Equipment",               "Ausrüstung",              "Ekwipunek",               "Снаряжение"},
  {"System",                  "System",                  "System",                  "Система"},
  {"Character",               "Charakter",               "Postać",                  "Персонаж"},
  {"No usable items",         "Keine nutzbaren Gegenstände", "Brak przedmiotów do użycia", "Нет подходящих предметов"},
  {" (Equipped)",             " (angelegt)",             " (założone)",             " (надето)"},
  {"Hold < / > to change page", "< / > halten zum Blättern", "Przytrzymaj < / >, by zmienić stronę", "Удерживайте < / > для смены страницы"},
  {"Added to the equipment wheel",     "Zum Ausrüstungsrad hinzugefügt", "Dodano do koła ekwipunku",  "Добавлено в колесо снаряжения"},
  {"Removed from the equipment wheel", "Vom Ausrüstungsrad entfernt",    "Usunięto z koła ekwipunku", "Убрано из колеса снаряжения"},
  {"Weapons",                 "Waffen",                  "Broń",                    "Оружие"},
  {"Magic",                   "Magie",                   "Magia",                   "Магия"},
  {"Potions",                 "Tränke",                  "Mikstury",                "Зелья"},
  {"Food",                    "Nahrung",                 "Jedzenie",                "Еда"},
  {"Maps and documents",      "Karten und Dokumente",    "Mapy i dokumenty",        "Карты и документы"},

  {"Resolution",              "Auflösung",               "Rozdzielczość",           "Разрешение"},
  {"Frame rate",              "Bildrate",                "Liczba klatek",           "Частота кадров"},
  {"Draw distance",           "Sichtweite",              "Zasięg widzenia",         "Дальность обзора"},
  {"Object distance",         "Objektsicht",             "Zasięg obiektów",         "Дальность объектов"},
  {"Off|On",                  "Aus|An",                  "Wył.|Wł.",                "Выкл|Вкл"},
  {"Off|256|512|1024|1536|2048","Aus|256|512|1024|1536|2048","Wył.|256|512|1024|1536|2048","Выкл|256|512|1024|1536|2048"},
  {"Shadows",                 "Schatten",                "Cienie",                  "Тени"},
  {"Brightness",              "Helligkeit",              "Jasność",                 "Яркость"},
  {"Contrast",                "Kontrast",                "Kontrast",                "Контраст"},
  {"Gamma",                   "Gamma",                   "Gamma",                   "Гамма"},

  // From the patch SAIS
  {"Day ",                    "Tag ",                    "Dzień ",                  "День "},
  {"Playtime - ",             "Spielzeit - ",            "Czas gry - ",             "Время игры - "},
  {"Level: ",                 "Stufe: ",                 "Poziom: ",                "Уров.: "},
  {"Learning Pts.: ",         "Lernpunkte: ",            "Punkty nauki: ",          "Очки обучения: "},
  {"XP to next Level: ",      "XP bis Aufstieg: ",       "Doświadczenie do nast. poziomu: ", "Опыта для след. уровня: "},
  {"Quest: ",                 "Quest: ",                 "Zadanie: ",               "Квест: "},
  {"Death Counter: ",         "Todes Counter: ",         "Licznik zgonów: ",        "Счетчик смерти: "},
  {"Already robbed",          "Bereits bestohlen",       "Już okradziony",          "Уже обворовано"},

  // The pages of ModOptions, English where a translation is missing
  {"Mod options", "Mod-Optionen", nullptr, nullptr},
  {"Display, convenience, gameplay, graphics and weather.",
   "Anzeige, Komfort, Spiel, Grafik und Wetter wie im Modstarter.", nullptr, nullptr},
  {"Pictures missing: switch on, restart with the mod starter.",
   "Bilder fehlen: einschalten, über den Modstarter neu starten.", nullptr, nullptr},
  {"None", "keine", nullptr, nullptr},
  {"Red", "Rot", nullptr, nullptr},
  {"Green", "Grün", nullptr, nullptr},
  {"Blue", "Blau", nullptr, nullptr},
  {"Display", "Anzeige", nullptr, nullptr},
  {"Size of the interface, experience bar, stats, compass and quest log.",
   "Oberflächengröße, Erfahrungsleiste, Werte, Kompass und Questlog.", nullptr, nullptr},
  {"Interface size", "Oberflächengröße", nullptr, nullptr},
  {"Menus, journal, inventory, dialogs and displays, if there is room.",
   "Menüs, Logbuch, Inventar, Dialoge und Anzeigen, soweit Platz ist.", nullptr, nullptr},
  {"Subtitle size", "Untertitelgröße", nullptr, nullptr},
  {"Size of the spoken lines, up to twice as large.",
   "Größe der gesprochenen Sätze, bis doppelt so groß.", nullptr, nullptr},
  {"Dialogue text size", "Dialoggröße", nullptr, nullptr},
  {"Size of the dialogue choices, up to twice as large.",
   "Größe der Dialogauswahl, bis doppelt so groß.", nullptr, nullptr},
  {"Journal size", "Logbuchgröße", nullptr, nullptr},
  {"Size of the journal, up to twice as large if there is room.",
   "Größe des Logbuchs, bis doppelt so groß, soweit Platz ist.", nullptr, nullptr},
  {"Experience bar", "Erfahrungsleiste", nullptr, nullptr},
  {"Shows the experience towards the next level.",
   "Zeigt oben rechts die Erfahrung bis zur nächsten Stufe.", nullptr, nullptr},
  {"Show stats", "Werte anzeigen", nullptr, nullptr},
  {"Time, learning points, experience, gold and ammunition.",
   "Uhrzeit, Lernpunkte, Erfahrung, Gold und Munition immer im Bild.", nullptr, nullptr},
  {"Compass", "Kompass", nullptr, nullptr},
  {"Compass in the top right corner.",
   "Kompass oben rechts.", nullptr, nullptr},
  {"Locate items", "Gegenstände finden", nullptr, nullptr},
  {"Hold V to mark the items nearby.",
   "Taste V halten: Gegenstände in der Nähe werden markiert.", nullptr, nullptr},
  {"Sort quest log", "Questlog sortieren", nullptr, nullptr},
  {"Quests with new entries come first and are colored.",
   "Quests mit neuen Einträgen stehen oben und sind farbig.", nullptr, nullptr},
  {"Color of new entries", "Farbe für Neues", nullptr, nullptr},
  {"Color of quests with new entries, needs the sorted quest log.",
   "Farbe neuer Einträge, braucht das sortierte Questlog.", nullptr, nullptr},
  {"Convenience", "Komfort", nullptr, nullptr},
  {"Autosave and fast forward.", "Automatisches Speichern und Zeitraffer.", nullptr, nullptr},
  {"Loot and inventory", "Beute und Inventar", nullptr, nullptr},
  {"Quick loot, size of the inventory and large item pictures.",
   "Quickloot, Größe des Inventars und große Gegenstandsbilder.", nullptr, nullptr},
  {"Quick loot", "Quickloot", nullptr, nullptr},
  {"G takes everything from the body or open chest in focus.",
   "Taste G nimmt alles aus der Leiche oder offenen Truhe im Fokus.", nullptr, nullptr},
  {"Inventory tabs", "Inventar-Reiter", nullptr, nullptr},
  {"Tabs with Q and E, search with F, your own stock while trading.",
   "Reiter mit Q und E, Suche mit F, eigener Bestand beim Handel.", nullptr, nullptr},
  {"Inventory size", "Inventargröße", nullptr, nullptr},
  {"Size of slots, tabs and texts, as far as the screen has room.",
   "Größe von Feldern, Reitern und Texten, soweit Platz ist.", nullptr, nullptr},
  {"Inventory columns", "Inventarspalten", nullptr, nullptr},
  {"Items side by side, as far as the screen has room.",
   "Gegenstände nebeneinander, soweit Platz ist.", nullptr, nullptr},
  {"Large item picture", "Großes Bild", nullptr, nullptr},
  {"The selected item turns large in front of the world.",
   "Der gewählte Gegenstand dreht sich groß im Vordergrund.", nullptr, nullptr},
  {"Size of the picture", "Größe des Bildes", nullptr, nullptr},
  {"Percent of the height of the screen, if there is room.",
   "Anteil an der Bildschirmhöhe, soweit Platz ist.", nullptr, nullptr},
  {"Lockpicking help", "Schlossknack-Hilfe", nullptr, nullptr},
  {"Shows the turns of the lock that were right so far.",
   "Zeigt die bisher passenden Drehungen am Schloss.", nullptr, nullptr},
  {"Autosave", "Autom. speichern", nullptr, nullptr},
  {"Saves on its own, never during fights and dialogs.",
   "Speichert von selbst, nie in Kämpfen und Gesprächen.", nullptr, nullptr},
  {"Minutes between", "Zeitabstand", nullptr, nullptr},
  {"Time between two autosaves.", "Zeit zwischen zwei automatischen Spielständen.", nullptr, nullptr},
  {"Autosave slots", "Anzahl Spielstände", nullptr, nullptr},
  {"So many autosaves are kept, the oldest one is overwritten.",
   "So viele bleiben erhalten, der älteste wird überschrieben.", nullptr, nullptr},
  {"Save after quests", "Auch nach Quests", nullptr, nullptr},
  {"Autosaves also after a solved quest and at a new chapter.",
   "Speichert auch nach gelösten Quests und neuen Kapiteln.", nullptr, nullptr},
  {"Fast forward", "Zeitraffer", nullptr, nullptr},
  {"Y switches the faster game speed on and off.",
   "Taste Y schaltet die schnellere Spielgeschwindigkeit an und aus.", nullptr, nullptr},
  {"Fast forward speed", "Tempo im Zeitraffer", nullptr, nullptr},
  {"So many times faster than normal.",
   "So viel Mal schneller als normal.", nullptr, nullptr},
  {"Gameplay", "Spiel", nullptr, nullptr},
  {"Sprinting, fighting and swimming.",
   "Rennen, Kämpfen und Schwimmen.", nullptr, nullptr},
  {"Sprint", "Dauerhaftes Rennen", nullptr, nullptr},
  {"Hold the right shift key to run faster, companions keep up.",
   "Rechte Umschalttaste halten: schneller laufen, Begleiter halten mit.", nullptr, nullptr},
  {"Strength to sprint", "Stärke zum Rennen", nullptr, nullptr},
  {"The hero needs this much strength to sprint.",
   "So viel Stärke braucht der Held zum Rennen.", nullptr, nullptr},
  {"Sun ray steps", "Schritte der Sonnenstrahlen", nullptr, nullptr},
  {"How far the sun moves before the rays follow, in 1/100 degree. Small is smoother.",
   "Wie weit die Sonne wandert, bis die Strahlen folgen, in 1/100 Grad. Klein ist flüssiger.", nullptr, nullptr},
  {"Night brightness", "Nachthelligkeit", nullptr, nullptr},
  {"The light from all around at night. 100 % as the game, less for darker nights.",
   "Das Umgebungslicht bei Nacht. 100 % wie im Spiel, weniger für dunklere Nächte.", nullptr, nullptr},
  {"Free aiming", "Freies Zielen", nullptr, nullptr},
  {"Aim scatter", "Streuung beim Zielen", nullptr, nullptr},
  {"Free aiming without a mod: the circle around the crosshair, smaller with talent.",
   "Freies Zielen ohne Mod: der Kreis ums Fadenkreuz, mit Talent kleiner.", nullptr, nullptr},
  {"Bow and crossbow: camera over the shoulder and crosshair.",
   "Bogen und Armbrust: Kamera über der Schulter und Fadenkreuz.", nullptr, nullptr},
  {"Spare friends", "Freunde schonen", nullptr, nullptr},
  {"The hero does not hurt friends unless they attack.",
   "Der Held verletzt keine Freunde, außer sie greifen an.", nullptr, nullptr},
  {"Remember attacks", "Schläge merken", nullptr, nullptr},
  {"A strike pressed while staggered or parrying follows right after.",
   "Ein Schlag, gedrückt beim Taumeln oder Parieren, folgt sofort danach.", nullptr, nullptr},
  {"Extra melee reach", "Zusätzliche Hiebweite", nullptr, nullptr},
  {"The hero's blows reach this much further. 0 as before.",
   "So viel weiter reichen die Hiebe des Helden. 0 wie vorher.", nullptr, nullptr},
  {"Sweeping blows", "Rundumhiebe", nullptr, nullptr},
  {"Blows hit several enemies. Changes the balance.",
   "Hiebe treffen mehrere Gegner. Ändert die Spielbalance.", nullptr, nullptr},
  {"Extra enemies", "Weitere Gegner", nullptr, nullptr},
  {"So many more enemies are hit by one blow.",
   "So viele weitere Gegner trifft ein Hieb.", nullptr, nullptr},
  {"Reach of the sweep", "Hieb-Reichweite", nullptr, nullptr},
  {"How far away the other enemies may be.",
   "So weit dürfen die weiteren Gegner entfernt sein.", nullptr, nullptr},
  {"Angle to dive", "Winkel zum Tauchen", nullptr, nullptr},
  {"The hero dives when you look down steeper than this.",
   "Der Held taucht, wenn der Blick steiler nach unten geht.", nullptr, nullptr},
  {"Waves carry you", "Wellen tragen", nullptr, nullptr},
  {"Swimming with the waves is faster. Needs coastal waves.",
   "Schwimmen mit den Wellen ist schneller. Braucht Küstenwellen.", nullptr, nullptr},
  {"Graphics", "Grafik", nullptr, nullptr},
  {"Bloom, depth of field, sharpening, relief and light.",
   "Leuchten, Tiefenschärfe, Nachschärfen, Relief und Licht.", nullptr, nullptr},
  {"Bloom", "Leuchten (Bloom)", nullptr, nullptr},
  {"Bright surfaces glow.", "Helle Flächen leuchten.", nullptr, nullptr},
  {"Bloom strength", "Leuchtstärke", nullptr, nullptr},
  {"How strongly bright surfaces glow.",
   "So stark leuchten helle Flächen.", nullptr, nullptr},
  {"Candles and lamps", "Kerzen und Lampen", nullptr, nullptr},
  {"How brightly candles, oil lamps and lanterns light their surroundings.",
   "So hell beleuchten Kerzen, Öllampen und Laternen ihre Umgebung.", nullptr, nullptr},
  {"Torches and fires", "Fackeln und Feuer", nullptr, nullptr},
  {"How brightly torches, camp fires and hearths light their surroundings.",
   "So hell beleuchten Fackeln, Lagerfeuer und Herdfeuer ihre Umgebung.", nullptr, nullptr},
  {"Fires only near people", "Feuer nur bei Leuten", nullptr, nullptr},
  {"A camp fire, torch or candle burns only if a person, orc or goblin is this close. 0: fires always burn.",
   "Lagerfeuer, Fackeln und Kerzen brennen nur, wenn ein Mensch, Ork oder Goblin so nah ist. 0: Feuer brennen immer.", nullptr, nullptr},
  {"Heat haze", "Hitzeflimmern", nullptr, nullptr},
  {"Hot air wavers over fires, torches, candles, lava and the flames of spells, and leans with the wind. 0 for none.",
   "Heiße Luft flimmert über Feuern, Fackeln, Kerzen, Lava und den Flammen von Zaubern und neigt sich mit dem Wind. 0 für keins.", nullptr, nullptr},
  {"Stained glass", "Buntglas", nullptr, nullptr},
  {"Church windows of mods glow as if light stood behind them and throw its colours onto floor and walls. 0 for none.",
   "Kirchenfenster von Mods leuchten, als stünde Licht dahinter, und werfen ihre Farben auf Boden und Wände. 0 für keine.", nullptr, nullptr},
  {"Real windows", "Echte Fenster", nullptr, nullptr},
  {"Windows painted on houses get a room behind the pane, mirror the sky and glow at night where someone is at home.",
   "Aufgemalte Fenster bekommen ein Zimmer hinter der Scheibe, spiegeln den Himmel und leuchten nachts, wo jemand zu Hause ist.", nullptr, nullptr},
  {"Minimum brightness", "Mindesthelligkeit", nullptr, nullptr},
  {"Nights and cellars never get darker than this. 0 leaves them as they are.",
   "Dunkler werden Nächte und Keller nie. 0 lässt sie, wie sie sind.", nullptr, nullptr},
  {"Depth of field", "Tiefenschärfe", nullptr, nullptr},
  {"Blurs the background in dialogs and cutscenes.",
   "Unscharfer Hintergrund in Gesprächen und Zwischensequenzen.", nullptr, nullptr},
  {"Also while playing", "Auch beim Spielen", nullptr, nullptr},
  {"Blurs the distance while playing too.",
   "Unscharfe Ferne auch beim Spielen, braucht die Tiefenschärfe.", nullptr, nullptr},
  {"Blur strength", "Unschärfe", nullptr, nullptr},
  {"How strong the blur of the depth of field is.",
   "So stark ist die Unschärfe der Tiefenschärfe.", nullptr, nullptr},
  {"Sharpen", "Nachschärfen", nullptr, nullptr},
  {"Sharpens the picture. Not with TAA, FSR and DLSS.",
   "Schärft das Bild nach. Nicht mit TAA, FSR und DLSS.", nullptr, nullptr},
  {"Sharpen strength", "Schärfe", nullptr, nullptr},
  {"How strongly the picture is sharpened.",
   "So stark wird das Bild nachgeschärft.", nullptr, nullptr},
  {"Texture relief", "Relief auf Texturen", nullptr, nullptr},
  {"Gives walls and ground depth from their textures.",
   "Wände und Boden bekommen Tiefe aus ihren Texturen.", nullptr, nullptr},
  {"Normal maps", "Normalmaps", nullptr, nullptr},
  {"Surfaces catch the light in detail. Needs a texture pack with normal maps.",
   "Oberflächen fangen das Licht mit Details. Braucht ein Texturpaket mit Normalmaps.", nullptr, nullptr},
  {"Normal map strength", "Stärke der Normalmaps", nullptr, nullptr},
  {"How deep the normal maps of the texture pack look.",
   "Wie tief die Normalmaps des Texturpakets wirken.", nullptr, nullptr},
  {"Indirect light", "Indirektes Licht", nullptr, nullptr},
  {"Needs ray tracing. Default: as set by GI in the graphics menu.",
   "Braucht Raytracing. Standard: wie GI im Grafikmenü.", nullptr, nullptr},
  {"Default|Off|Method 1|Method 2|Method 3|Method 4",
   "Standard|Aus|Verfahren 1|Verfahren 2|Verfahren 3|Verfahren 4", nullptr, nullptr},
  {"Water and weather", "Wasser und Wetter", nullptr, nullptr},
  {"Waves, foam, rain, thunderstorms and fog.",
   "Wellen, Schaum, Regen, Gewitter und Nebel.", nullptr, nullptr},
  {"Ripples", "Kräuselwellen", nullptr, nullptr},
  {"Small ripples on the water.", "Kleine Wellen auf dem Wasser.", nullptr, nullptr},
  {"Foam", "Schaum", nullptr, nullptr},
  {"Foam at the shore and on high waves.",
   "Schaum am Ufer und auf hohen Wellen.", nullptr, nullptr},
  {"Coastal waves", "Küstenwellen", nullptr, nullptr},
  {"The waves of the sea run to the shore and break there.",
   "Meereswellen laufen auf die Küste zu und brechen dort.", nullptr, nullptr},
  {"Rough sea", "Seegang", nullptr, nullptr},
  {"How far the world and its objects are drawn, next to the game's own limit.", "Wie weit Welt und Objekte gezeichnet werden, gemessen an der Grenze des Spiels.", nullptr, nullptr},
  {"Moon phases", "Mondphasen", nullptr, nullptr},
  {"The moon waxes, wanes, rises and sets; thin moons give darker nights.", "Der Mond nimmt zu und ab, geht auf und unter; ohne ihn sind die Nächte dunkler.", nullptr, nullptr},
  {"Moonlight", "Mondlicht", nullptr, nullptr},
  {"Light and shadows of the moon at night. Needs moon phases.", "Licht und Schatten des Mondes in der Nacht. Braucht die Mondphasen.", nullptr, nullptr},
  {"Day length", "Tageslänge", nullptr, nullptr},
  {"Hours from sunrise to sunset, around one o'clock at noon.", "Stunden von Sonnenaufgang bis -untergang, die Mitte liegt um 13 Uhr.", nullptr, nullptr},
  {"Smooth animations", "Weiche Bewegungen", nullptr, nullptr},
  {"Changes between animations are eased instead of jumping.", "Übergänge zwischen Animationen laufen weich ineinander.", nullptr, nullptr},
  {"Feet on the ground", "Füße auf dem Boden", nullptr, nullptr},
  {"Feet stand on stairs and slopes instead of floating or sinking.", "Füße stehen auf Treppen und Hängen, statt zu schweben oder zu versinken.", nullptr, nullptr},
  {"Lean while moving", "Körpergewicht", nullptr, nullptr},
  {"Characters lean into turns, when setting off and when braking.", "Figuren legen sich in Kurven und beim Anlaufen und Bremsen ins Zeug.", nullptr, nullptr},
  {"People look at you", "Blicke", nullptr, nullptr},
  {"Heads and shoulders turn to a speaker or to the hero nearby.", "Kopf und Oberkörper wenden sich Sprechenden oder dem Helden in der Nähe zu.", nullptr, nullptr},
  {"Roll past edges", "An Kanten abrollen", nullptr, nullptr},
  {"The hero slides along walls and around corners instead of sticking.", "Der Held gleitet an Wänden und um Ecken, statt hängenzubleiben.", nullptr, nullptr},
  {"Weather pace", "Wettertempo", nullptr, nullptr},
  {"How fast clouds gather and storms come and go.", "Wie schnell Wolken aufziehen und Gewitter kommen und gehen.", nullptr, nullptr},
  {"Sea and water", "Meer und Wasser", nullptr, nullptr},
  {"Waves, foam and ripples.", "Wellen, Schaum und Kräuselung.", nullptr, nullptr},
  {"Clouds, haze and wind", "Wolken, Dunst und Wind", nullptr, nullptr},
  {"How the weather looks.", "Wie das Wetter aussieht.", nullptr, nullptr},
  {"Weather", "Wetter", nullptr, nullptr},
  {"Random weather and starting it at once.", "Zufallswetter und sofort starten.", nullptr, nullptr},
  {"All trees sway", "Alle Bäume im Sturm", nullptr, nullptr},
  {"In a gale also the trees and bushes move that the world keeps still.", "Im Sturm auch Bäume und Büsche, die sonst stillstehen.", nullptr, nullptr},
  {"Grass gives way", "Gras weicht aus", nullptr, nullptr},
  {"Grass and bushes bend away from characters walking through them.", "Gras und Büsche biegen sich vor Figuren zur Seite, die hindurchgehen.", nullptr, nullptr},
  {"Low clouds", "Tiefe Wolken", nullptr, nullptr},
  {"Clouds that drift over the valleys and along the horizon. 0 for none.", "Wolken, die über Täler und am Horizont entlangziehen. 0 für keine.", nullptr, nullptr},
  {"Ground fog", "Bodennebel", nullptr, nullptr},
  {"Fog in the hollows in the morning, after rain and in fog weather. 0 for none.", "Nebel in Senken am Morgen, nach Regen und bei Nebelwetter. 0 für keinen.", nullptr, nullptr},
  {"Wet land", "Nasses Land", nullptr, nullptr},
  {"Rain leaves the land dark and glossy, with puddles. Not under a roof.", "Regen macht das Land dunkel und glänzend, mit Pfützen. Nicht unter Dächern.", nullptr, nullptr},
  {"Wetness strength", "Stärke der Nässe", nullptr, nullptr},
  {"How dark and glossy wet land gets and how large the puddles grow.", "Wie dunkel und glänzend nasses Land wird und wie groß die Pfützen.", nullptr, nullptr},
  {"Lying hail", "Liegender Graupel", nullptr, nullptr},
  {"Graupel of April showers stays on the ground and roofs as a thin white layer until it melts.", "Graupel aus Aprilschauern bleibt als dünne weiße Schicht auf Boden und Dächern liegen, bis er schmilzt.", nullptr, nullptr},
  {"Fog density", "Nebeldichte", nullptr, nullptr},
  {"Thickness of fog and of the mist in rain. 0 for none.", "Dichte von Nebel und Regendunst. 0 für keinen.", nullptr, nullptr},
  {"  start now", "  jetzt starten", nullptr, nullptr},
  {"This weather comes up now, within a minute. No rain indoors.", "Dieses Wetter zieht jetzt auf, in einer Minute. Nicht in Räumen.", nullptr, nullptr},
  {"Locate loot", "Auch Beute markieren", nullptr, nullptr},
  {"Holding V also marks chests and bodies with loot.", "V markiert auch Truhen und Leichen mit Beute.", nullptr, nullptr},
  {"Loose items too", "Auch lose Sachen", nullptr, nullptr},
  {"G also picks up what lies around. Owners notice a theft.", "G sammelt auch ein, was herumliegt. Besitzer merken es.", nullptr, nullptr},
  {"Right mouse button", "Rechte Maustaste", nullptr, nullptr},
  {"The right mouse button loots too, with the weapon put away.", "Plündert auch mit rechts, bei weggesteckter Waffe.", nullptr, nullptr},
  {"Leave property", "Fremdes lassen", nullptr, nullptr},
  {"Loose items that belong to somebody are not picked up.", "Fremde lose Gegenstände bleiben liegen.", nullptr, nullptr},
  {"Distance haze", "Dunst in der Ferne", nullptr, nullptr},
  {"Strength of the bluish haze far away. Fog weather stays.", "Stärke des blauen Dunsts in der Ferne. Nebel bleibt.", nullptr, nullptr},
  {"Sun rays", "Sonnenstrahlen", nullptr, nullptr},
  {"Rays of light through trees, doors and gaps. 0 for none.", "Lichtstrahlen durch Bäume, Türen und Lücken. 0 für keine.", nullptr, nullptr},
  {"Height of the waves of the sea, with weather and swell.", "Höhe der Meereswellen, samt Wetter und Dünung.", nullptr, nullptr},
  {"Random weather", "Zufälliges Wetter", nullptr, nullptr},
  {"Every day brings its own weather, with the chances below.",
   "Jeder Tag bringt sein eigenes Wetter, mit den Anteilen darunter.", nullptr, nullptr},
  {"Overcast days", "Bedeckte Tage", nullptr, nullptr},
  {"Rainy days", "Regentage", nullptr, nullptr},
  {"Thunderstorms", "Gewittertage", nullptr, nullptr},
  {"Clouds from the game", "Wolken aus dem Spiel", nullptr, nullptr},
  {"The clouds take their shape from the sky pictures of the game. Off: computed.",
   "Die Wolken nehmen ihre Form aus den Himmelsbildern des Spiels. Aus: berechnet.", nullptr, nullptr},
  {"3D clouds", "3D-Wolken", nullptr, nullptr},
  {"Clouds with height and depth instead of a flat deck. Costs speed.",
   "Wolken mit Höhe und Tiefe statt einer flachen Decke. Kostet Tempo.", nullptr, nullptr},
  {"Gales", "Sturmtage", nullptr, nullptr},
  {"Days with a storm of wind. All six together 100 % at most.",
   "Tage mit Sturm. Alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"April days", "Apriltage", nullptr, nullptr},
  {"Days of April weather: showers and sunshine. All six together 100 % at most.",
   "Tage mit Aprilwetter: Schauer und Sonne. Alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Wind strength", "Windstärke", nullptr, nullptr},
  {"How hard the wind of the weather blows. 0 for a calm.", "Wie stark der Wind des Wetters weht. 0 für Windstille.", nullptr, nullptr},
  {"Foggy days", "Nebeltage", nullptr, nullptr},
  {"Days with clouds. All six together 100 % at most.",
   "Tage mit Wolken. Alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Days with rain. All six together 100 % at most.",
   "Tage mit Regen. Alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Days with a thunderstorm. All six together 100 % at most.",
   "Tage mit Gewitter. Alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Days with morning fog. All six together 100 % at most.",
   "Tage mit Morgennebel. Alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {" degrees", " Grad", nullptr, nullptr},
  };

UiText::Lang                                 current = UiText::Lang::EN;
std::unordered_map<std::string_view,std::string> translated;

char32_t nextCodepoint(std::string_view s, size_t& i) {
  const auto c = uint8_t(s[i++]);
  if(c<0x80)
    return c;
  const int extra = c>=0xF0 ? 3 : (c>=0xE0 ? 2 : 1);
  char32_t cp = c & (0x3F>>extra);
  for(int k=0; k<extra && i<s.size(); ++k)
    cp = (cp<<6) | (uint8_t(s[i++]) & 0x3F);
  return cp;
  }

// One byte of the code page the game's fonts are drawn in
char toCodePage(char32_t cp, UiText::Lang lang) {
  if(cp<0x80)
    return char(cp);
  switch(lang) {
    case UiText::Lang::RU: // windows-1251
      if(cp>=0x410 && cp<=0x44F) return char(0xC0 + (cp-0x410));
      if(cp==0x401) return char(0xA8);
      if(cp==0x451) return char(0xB8);
      break;
    case UiText::Lang::PL: { // windows-1250
      static const std::pair<char32_t,uint8_t> pl[] = {
        {0x105,0xB9},{0x104,0xA5},{0x107,0xE6},{0x106,0xC6},{0x119,0xEA},{0x118,0xCA},{0x142,0xB3},{0x141,0xA3},
        {0x144,0xF1},{0x143,0xD1},{0xF3,0xF3},{0xD3,0xD3},{0x15B,0x9C},{0x15A,0x8C},{0x17A,0x9F},{0x179,0x8F},
        {0x17C,0xBF},{0x17B,0xAF},
        };
      for(auto& [u,b]:pl)
        if(u==cp) return char(b);
      break;
      }
    case UiText::Lang::DE: // windows-1252 matches Latin-1 for these
      if(cp>=0xA0 && cp<=0xFF) return char(cp);
      break;
    case UiText::Lang::EN:
      break;
    }
  return '?';
  }

std::string encode(std::string_view utf8, UiText::Lang lang) {
  std::string ret;
  for(size_t i=0; i<utf8.size();)
    ret.push_back(toCodePage(nextCodepoint(utf8,i),lang));
  return ret;
  }
}

void UiText::detect(const zenkit::DaedalusScript& script) {
  // Letters only these languages use, as their code page stores them
  size_t letters = 0, cyrillic = 0, polish = 0, german = 0;
  for(auto& sym:script.symbols()) {
    if(sym.type()!=zenkit::DaedalusDataType::STRING || !sym.is_const())
      continue;
    for(uint16_t i=0; i<sym.count(); ++i) {
      for(const char ch:sym.get_string(i)) {
        const auto c = uint8_t(ch);
        if((c>='A' && c<='Z') || (c>='a' && c<='z') || c>=0x80)
          ++letters;
        if(c>=0xC0 || c==0xA8 || c==0xB8)
          ++cyrillic;
        if(c==0xB9 || c==0xA5 || c==0xEA || c==0xCA || c==0xB3 || c==0xA3 || c==0x9C || c==0x8C || c==0xBF || c==0xAF || c==0x9F || c==0x8F)
          ++polish;
        if(c==0xE4 || c==0xFC || c==0xDF || c==0xC4 || c==0xDC)
          ++german;
        }
      }
    }

  Lang lang = Lang::EN;
  if(letters>0 && cyrillic*4>letters)
    lang = Lang::RU;
  else if(polish>2 && polish>german)
    lang = Lang::PL;
  else if(german>2)
    lang = Lang::DE;

  if(lang==current && !translated.empty())
    return;
  current = lang;
  translated.clear();
  if(lang!=Lang::EN) {
    for(auto& e:entries) {
      const char* t = lang==Lang::RU ? e.ru : (lang==Lang::PL ? e.pl : e.de);
      if(t!=nullptr)
        translated[e.en] = encode(t,lang);
      }
    }
  static const char* names[] = {"English","German","Polish","Russian"};
  Log::i("Interface language: ", names[int(lang)]);
  }

UiText::Lang UiText::language() {
  return current;
  }

std::string_view UiText::tr(std::string_view en) {
  auto it = translated.find(en);
  return it!=translated.end() ? std::string_view(it->second) : en;
  }
