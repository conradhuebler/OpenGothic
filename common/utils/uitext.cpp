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
  {"Combined screen", "Sammelbildschirm", nullptr, nullptr},
  {"Inventory, journal, character and crafting on one screen.", "Inventar, Logbuch, Charakter und Handwerk auf einem Bildschirm.", nullptr, nullptr},
  {"One screen for all", "Alles auf einem", nullptr, nullptr},
  {"The keys for inventory, character and journal open one screen with all of them and crafting.", "Die Tasten für Inventar, Charakter und Logbuch öffnen einen Bildschirm mit allem und dem Handwerk.", nullptr, nullptr},
  {"Game waits", "Spiel wartet", nullptr, nullptr},
  {"The game stands still while the combined screen is open.", "Solange der Sammelbildschirm offen ist, steht das Spiel.", nullptr, nullptr},
  {"All", "Alles", nullptr, nullptr},
  {"Armor", "Rüstung", nullptr, nullptr},
  {"Other", "Sonstiges", nullptr, nullptr},
  {"Crafting", "Handwerk", nullptr, nullptr},
  {"Running", "Laufend", nullptr, nullptr},
  {"Solved", "Erledigt", nullptr, nullptr},
  {"Failed", "Gescheitert", nullptr, nullptr},
  {"Notes", "Notizen", nullptr, nullptr},
  {"Possible now", "Jetzt möglich", nullptr, nullptr},
  {"Learned", "Gelernt", nullptr, nullptr},
  {"Not learned yet", "Noch nicht gelernt", nullptr, nullptr},
  {"Alchemy table", "Alchemietisch", nullptr, nullptr},
  {"Rune table", "Runentisch", nullptr, nullptr},
  {"Forge", "Schmiede", nullptr, nullptr},
  {"Nothing here", "Hier ist nichts", nullptr, nullptr},
  {"Missing: ", "Es fehlt: ", nullptr, nullptr},
  {"Requirements not met", "Anforderungen nicht erfüllt", nullptr, nullptr},
  {"A step of the work at this station.", "Ein Arbeitsschritt an dieser Station.", nullptr, nullptr},
  {"Made at this station; here only shown.", "Wird an dieser Station hergestellt; hier nur angezeigt.", nullptr, nullptr},
  {"Level", "Stufe", nullptr, nullptr},
  {"Experience", "Erfahrung", nullptr, nullptr},
  {"Learning points", "Lernpunkte", nullptr, nullptr},
  {"Attributes", "Attribute", nullptr, nullptr},
  {"Strength", "Stärke", nullptr, nullptr},
  {"Dexterity", "Geschick", nullptr, nullptr},
  {"Protection", "Schutz", nullptr, nullptr},
  {"Blunt", "Stumpfe Waffen", nullptr, nullptr},
  {"Arrows", "Pfeile", nullptr, nullptr},
  {"Skills", "Talente", nullptr, nullptr},
  {"Left/Right: panel   Q/E: filter or turn   Up/Down: select   Enter: use or mark   PgUp/PgDn: read   Esc: close", "Links/Rechts: Feld   Q/E: Filter, drehen   Hoch/Runter: wählen   Enter: benutzen, markieren   Bild auf/ab: lesen   Esc: schließen", nullptr, nullptr},
  {"Quest", "Quest", nullptr, nullptr},
  {"For the quest: ", "Für die Quest: ", nullptr, nullptr},
  {"Perhaps for: ", "Vielleicht für: ", nullptr, nullptr},
  {"Guessed: only the name stands in the journal.", "Vermutet: nur der Name steht im Logbuch.", nullptr, nullptr},
  {"Marked quests still need:", "Markierte Quests brauchen noch:", nullptr, nullptr},
  {"Items on number keys", "Schnellplätze", nullptr, nullptr},
  {"Put items on 1 to 0 (Shift and a number in the inventory). A used slot takes over its key.",
   "Gegenstände auf 1 bis 0 (im Inventar Umschalt und Zahl). Ein belegter Platz übernimmt seine Taste.", nullptr, nullptr},
  {"draw melee weapon", "Nahkampfwaffe ziehen", nullptr, nullptr},
  {"draw ranged weapon", "Fernkampfwaffe ziehen", nullptr, nullptr},
  {"spell slot ", "Zauberplatz ", nullptr, nullptr},
  {"instead of: ", "statt: ", nullptr, nullptr},
  {"Number keys (1-0 puts the chosen item there):", "Schnellplätze (1-0 legt den Gegenstand darauf):", nullptr, nullptr},
  {"Say when gathered", "Meldung: beisammen", nullptr, nullptr},
  {"A message once all items a running quest needs are in the inventory.",
   "Eine Meldung, sobald alle Gegenstände für eine laufende Quest im Inventar sind.", nullptr, nullptr},
  {"Items gathered: ", "Gegenstände beisammen: ", nullptr, nullptr},
  {"Older", "Weitere", nullptr, nullptr},
  {"New entries", "Neue Einträge", nullptr, nullptr},
  {"Hit points", "Lebenspunkte", nullptr, nullptr},
  {"Edged weapons", "Schnittwaffen", nullptr, nullptr},
  {"Mod options", "Mod-Optionen", nullptr, nullptr},
  {"What OpenGothic adds to the game, sorted by topic.", "Was OpenGothic zum Spiel dazugibt, nach Themen sortiert.", nullptr, nullptr},
  {"Pictures missing: switch on, restart with the mod starter.", "Bilder fehlen noch: einschalten und über den Modstarter neu starten.", nullptr, nullptr},
  {"None", "keine", nullptr, nullptr},
  {"Red", "Rot", nullptr, nullptr},
  {"Green", "Grün", nullptr, nullptr},
  {"Blue", "Blau", nullptr, nullptr},
  {"Display", "Anzeige", nullptr, nullptr},
  {"Size of the interface and what it shows.", "Größe der Oberfläche und was sie anzeigt.", nullptr, nullptr},
  {"Interface size", "Oberflächengröße", nullptr, nullptr},
  {"Size of menus, journal, inventory, dialogs and displays, as far as there is room.", "Größe von Menüs, Logbuch, Inventar, Dialogen und Anzeigen.", nullptr, nullptr},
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
  {"Shows the experience towards the next level at the top right.", "Zeigt oben rechts die Erfahrung bis zur nächsten Stufe.", nullptr, nullptr},
  {"Show stats", "Werte anzeigen", nullptr, nullptr},
  {"Shows time, learning points, experience, gold and ammunition all the time.", "Zeigt Zeit, Lernpunkte, Erfahrung, Gold und Munition dauernd an.", nullptr, nullptr},
  {"Compass", "Kompass", nullptr, nullptr},
  {"Shows a compass in the top right corner.", "Zeigt oben rechts einen Kompass.", nullptr, nullptr},
  {"Locate items", "Gegenstände finden", nullptr, nullptr},
  {"Hold V to mark the items nearby.", "Solange V gedrückt ist, werden Gegenstände in der Nähe markiert.", nullptr, nullptr},
  {"Sort quest log", "Questlog sortieren", nullptr, nullptr},
  {"Quests with new entries come first and are colored.",
   "Quests mit neuen Einträgen stehen oben und sind farbig.", nullptr, nullptr},
  {"Quest items", "Quest-Gegenstände", nullptr, nullptr},
  {"The journal says what a quest still wants you to bring.", "Das Logbuch nennt, was für eine Quest noch zu besorgen ist.", nullptr, nullptr},
  {"Off|Mentioned only|All", "Aus|nur Erwähntes|Alles", nullptr, nullptr},
  {"Still needed: ", "Noch zu besorgen: ", nullptr, nullptr},
  {" of ", " von ", nullptr, nullptr},
  {" or ", " oder ", nullptr, nullptr},
  {"Color of new entries", "Farbe für Neues", nullptr, nullptr},
  {"The color of quests with new entries.", "Die Farbe der Quests mit neuen Einträgen.", nullptr, nullptr},
  {"Comfort", "Komfort", nullptr, nullptr},
  {"Autosave, fast forward and lockpicking.", "Automatisches Speichern, Zeitraffer und Schlösser.", nullptr, nullptr},
  {"Inventory and loot", "Inventar und Beute", nullptr, nullptr},
  {"Quick loot, inventory and item pictures.", "Schnelles Plündern, Inventar und Gegenstandsbilder.", nullptr, nullptr},
  {"Quick loot", "Quickloot", nullptr, nullptr},
  {"G takes everything from the body or open chest in focus.",
   "Taste G nimmt alles aus der Leiche oder offenen Truhe im Fokus.", nullptr, nullptr},
  {"Inventory tabs", "Inventar-Reiter", nullptr, nullptr},
  {"Tabs with Q and E, search with F and your own stock while trading.", "Reiter mit Q und E, Suche mit F und eigener Bestand beim Handel.", nullptr, nullptr},
  {"Inventory size", "Inventargröße", nullptr, nullptr},
  {"Size of slots, tabs and texts, as far as the screen has room.",
   "Größe von Feldern, Reitern und Texten, soweit Platz ist.", nullptr, nullptr},
  {"Inventory columns", "Inventarspalten", nullptr, nullptr},
  {"Number of items side by side, as far as the screen has room.", "Anzahl der Gegenstände nebeneinander, soweit Platz ist.", nullptr, nullptr},
  {"Large item picture", "Großes Bild", nullptr, nullptr},
  {"The selected item turns large in front of the world.",
   "Der gewählte Gegenstand dreht sich groß im Vordergrund.", nullptr, nullptr},
  {"Size of the picture", "Größe des Bildes", nullptr, nullptr},
  {"Share of the height of the screen the picture takes.", "Anteil der Bildschirmhöhe, den das Bild einnimmt.", nullptr, nullptr},
  {"Lockpicking help", "Schlossknack-Hilfe", nullptr, nullptr},
  {"Shows the turns of the lock that were right so far.", "Zeigt die bisher richtigen Drehungen am Schloss.", nullptr, nullptr},
  {"Autosave", "Autom. speichern", nullptr, nullptr},
  {"Saves on its own, but never during fights and dialogs.", "Speichert von selbst, aber nie in Kämpfen und Gesprächen.", nullptr, nullptr},
  {"Minutes between", "Zeitabstand", nullptr, nullptr},
  {"Time between two autosaves.", "Zeit zwischen zwei automatischen Spielständen.", nullptr, nullptr},
  {"Autosave slots", "Spielstände", nullptr, nullptr},
  {"So many autosaves are kept before the oldest one is overwritten.", "So viele Stände bleiben erhalten, bevor der älteste überschrieben wird.", nullptr, nullptr},
  {"Save after quests", "Auch nach Quests", nullptr, nullptr},
  {"Saves also after a solved quest and at a new chapter.", "Speichert auch nach gelösten Quests und bei neuen Kapiteln.", nullptr, nullptr},
  {"Fast forward", "Zeitraffer", nullptr, nullptr},
  {"Y switches the faster game speed on and off.",
   "Taste Y schaltet die schnellere Spielgeschwindigkeit an und aus.", nullptr, nullptr},
  {"Fast forward speed", "Tempo", nullptr, nullptr},
  {"So many times faster than normal.",
   "So viel Mal schneller als normal.", nullptr, nullptr},
  {"Movement", "Bewegung", nullptr, nullptr},
  {"Sprinting, swimming and how people move.", "Rennen, Schwimmen und wie sich Figuren bewegen.", nullptr, nullptr},
  {"Cut corners", "Ecken abkürzen", nullptr, nullptr},
  {"People skip a corner of their way if the straight walk is free.", "Leute laufen gerade, wo der Weg frei ist, statt jede Ecke mitzunehmen.", nullptr, nullptr},
  {"Skip unseen walks", "Ungesehene Wege abkürzen", nullptr, nullptr},
  {"People you cannot see are moved ahead on their way.", "Wen man nicht sieht, der wird auf seinem Weg ein Stück vorgerückt.", nullptr, nullptr},
  {"Sprint", "Sprinten", nullptr, nullptr},
  {"Hold a shift key to run faster, and companions keep up.", "Umschalttaste halten, um schneller zu laufen; Begleiter halten mit.", nullptr, nullptr},
  {"Sprint on left shift", "Sprinten auf links Umschalt", nullptr, nullptr},
  {"Sprinting on the left shift key, walking on the right one.", "Sprinten auf der linken Umschalttaste, Gehen auf der rechten.", nullptr, nullptr},
  {"Strength to sprint", "Nötige Stärke", nullptr, nullptr},
  {"The hero needs this much strength to sprint.", "So viel Stärke braucht der Held zum Sprinten.", nullptr, nullptr},
  {"Sun ray steps", "Strahlenschritt", nullptr, nullptr},
  {"Fine tuning: a smaller value moves the rays more smoothly.", "Feineinstellung: Kleinere Werte bewegen die Strahlen flüssiger.", nullptr, nullptr},
  {"Night brightness", "Nachthelligkeit", nullptr, nullptr},
  {"Light at night; 200 % is half of what the game has, less makes darker nights.", "Licht in der Nacht: 200 % ist halb so viel wie im Spiel, weniger macht dunklere Nächte.", nullptr, nullptr},
  {"Free aiming", "Freies Zielen", nullptr, nullptr},
  {"Aim scatter", "Streuung", nullptr, nullptr},
  {"Size of the circle arrows may hit around the crosshair, smaller with talent.", "Wie weit Pfeile danebengehen können, mit Talent weniger.", nullptr, nullptr},
  {"Bow and crossbow with a camera over the shoulder and a crosshair.", "Bogen und Armbrust mit Schulterkamera und Fadenkreuz.", nullptr, nullptr},
  {"Friend spared - strike again to hit", "Freund verschont - noch ein Hieb trifft", nullptr, nullptr},
  {"Spare friends", "Freunde schonen", nullptr, nullptr},
  {"A first blow does not hurt friends; a second one at the same friend counts.", "Ein erster Hieb verletzt Freunde nicht, ein zweiter auf denselben Freund zählt.", nullptr, nullptr},
  {"Remember attacks", "Schläge merken", nullptr, nullptr},
  {"A strike pressed while staggered or parrying follows right after.", "Ein Schlag, gedrückt beim Taumeln oder Parieren, folgt gleich danach.", nullptr, nullptr},
  {"Extra melee reach", "Zusätzliche Hiebweite", nullptr, nullptr},
  {"The hero's blows reach this much further than in the game.", "So viel weiter als im Spiel reichen die Hiebe des Helden.", nullptr, nullptr},
  {"Dodge by distance", "Ausweichen nur durch Abstand", nullptr, nullptr},
  {"A blow dodges only by getting out of reach.", "Wer in Reichweite bleibt, wird trotz Rückwärtssprung getroffen.", nullptr, nullptr},
  {"Sweeping blows", "Rundumhiebe", nullptr, nullptr},
  {"Blows hit several enemies, which changes the balance.", "Hiebe treffen mehrere Gegner, was die Balance ändert.", nullptr, nullptr},
  {"Extra enemies", "Weitere Gegner", nullptr, nullptr},
  {"So many more enemies are hit by one blow.",
   "So viele weitere Gegner trifft ein Hieb.", nullptr, nullptr},
  {"Reach of the sweep", "Hieb-Reichweite", nullptr, nullptr},
  {"How far away the other enemies may be.",
   "So weit dürfen die weiteren Gegner entfernt sein.", nullptr, nullptr},
  {"Dive by looking down", "Tauchen durch Blick", nullptr, nullptr},
  {"Off: the hero dives with C or the jump key only.",
   "Aus: Getaucht wird nur mit C oder der Sprungtaste.", nullptr, nullptr},
  {"Waves carry you", "Wellen tragen", nullptr, nullptr},
  {"Waves push a swimmer along; with them he is faster. Needs coastal waves (page Water).", "Wellen schieben Schwimmende mit; mit ihnen ist man schneller. Braucht Küstenwellen.", nullptr, nullptr},
  {"Picture", "Bild", nullptr, nullptr},
  {"Draw distance, bloom, blur and sharpness.", "Sichtweite, Leuchten, Unschärfe und Schärfe.", nullptr, nullptr},
  {"Bloom", "Leuchten (Bloom)", nullptr, nullptr},
  {"Bright surfaces glow.", "Helle Flächen leuchten.", nullptr, nullptr},
  {"Bloom strength", "Leuchtstärke", nullptr, nullptr},
  {"How strongly bright surfaces glow.",
   "So stark leuchten helle Flächen.", nullptr, nullptr},
  {"Candles and lamps", "Kerzen und Lampen", nullptr, nullptr},
  {"How brightly candles, oil lamps and lanterns shine.", "Wie hell Kerzen, Öllampen und Laternen leuchten.", nullptr, nullptr},
  {"Torches and fires", "Fackeln und Feuer", nullptr, nullptr},
  {"How brightly torches, camp fires and hearths shine.", "Wie hell Fackeln, Lagerfeuer und Herdfeuer leuchten.", nullptr, nullptr},
  {"Reach of candles and lamps", "Reichweite von Kerzen und Lampen", nullptr, nullptr},
  {"How far candles, oil lamps and lanterns light; farther costs some speed.", "Wie weit Kerzen, Öllampen und Laternen leuchten; weiter kostet etwas Leistung.", nullptr, nullptr},
  {"Camp fires rest by day", "Lagerfeuer ruhen tags", nullptr, nullptr},
  {"Camp fires without a kettle or spit only glow and smoke until sunset.", "Lagerfeuer ohne Kessel oder Spieß glimmen und rauchen bis Sonnenuntergang nur.", nullptr, nullptr},
  {"Lanterns at night", "Laternen und Fackeln nachts", nullptr, nullptr},
  {"Lamps, lanterns and torches out of doors are lit from sunset to sunrise.",
   "Laternen, Lampen und Fackeln im Freien brennen nur von Sonnenuntergang bis Sonnenaufgang.", nullptr, nullptr},
  {"Torch in a fight", "Fackel im Kampf", nullptr, nullptr},
  {"With a one-handed weapon the hero keeps the torch in the left hand.",
   "Mit einer Einhandwaffe bleibt die Fackel in der linken Hand.", nullptr, nullptr},
  {"Torches at night", "Fackeln bei Nacht", nullptr, nullptr},
  {"People out of doors carry a torch at night.", "Wer draußen ist, trägt nachts eine Fackel.", nullptr, nullptr},
  {"No torch near lights", "Keine Fackel am Licht", nullptr, nullptr},
  {"No torch this close to a light; up to 2.5 times as far some carry one; 0 ignores lights.", "So nah an einem Licht keine Fackel; bis 2,5-mal so weit tragen manche eine; 0: Lichter egal.", nullptr, nullptr},
  {"Torches out before sunrise", "Fackeln aus vor Sonnenaufgang", nullptr, nullptr},
  {"So long before sunrise the torches are put away.", "So lange vor Sonnenaufgang werden die Fackeln weggesteckt.", nullptr, nullptr},
  {"Torches lit after sunset", "Fackeln an nach Sonnenuntergang", nullptr, nullptr},
  {"So long after sunset torches and lanterns are lit.", "So lange nach Sonnenuntergang werden Fackeln und Laternen angezündet.", nullptr, nullptr},
  {"Length of dusk and dawn", "Dauer der Dämmerung", nullptr, nullptr},
  {"How long the sky takes to get dark and light; 100 % is the game.", "Wie lange der Himmel zum Dunkel- und Hellwerden braucht; 100 % wie im Spiel.", nullptr, nullptr},
  {"People", "Leute", nullptr, nullptr},
  {"How the people of the world behave.", "Wie sich die Leute der Welt verhalten.", nullptr, nullptr},
  {"Peace radius", "Friedensradius", nullptr, nullptr},
  {"People leave animals alone that are farther off and trouble nobody; 0 as in the game.", "Leute lassen fernere Tiere in Ruhe, die niemanden angreifen; 0 wie im Spiel.", nullptr, nullptr},
  {"Torch shadows", "Fackelschatten", nullptr, nullptr},
  {"Torches this close cast shadows; farther ones only give light.", "So nahe Fackeln werfen Schatten, fernere leuchten nur.", nullptr, nullptr},
  {"Fires only near people", "Feuer nur bei Leuten", nullptr, nullptr},
  {"Fires burn only with somebody this close; 0 means they always burn.", "Feuer brennen nur, wenn jemand so nah ist; bei 0 brennen sie immer.", nullptr, nullptr},
  {"Heat haze", "Hitzeflimmern", nullptr, nullptr},
  {"Fire", "Feuer", nullptr, nullptr},
  {"Real fire", "Echtes Feuer", nullptr, nullptr},
  {"Flames of torches, camp fires and candles are computed in place of the pictures.", "Flammen von Fackeln, Lagerfeuern und Kerzen werden berechnet statt aus Bildern gezeigt.", nullptr, nullptr},
  {"Original|Volume|Volume and flow", "Original|Volumen|Volumen und Strömung", nullptr, nullptr},
  {"Hot air over flames, lava and sun-baked desert ground; 0 for none.", "Heiße Luft flimmert über Flammen, Lava und heißem Wüstenboden; 0 schaltet das ab.", nullptr, nullptr},
  {"Stained glass", "Buntglas", nullptr, nullptr},
  {"Fire burns", "Feuer brennt", nullptr, nullptr},
  {"Flames hurt the hero, and others while they fight; armor against fire protects.", "Flammen verletzen den Helden und Kämpfende; Feuerschutz der Rüstung hilft.", nullptr, nullptr},
  {"Hiding in the dark", "Verstecken im Dunkeln", nullptr, nullptr},
  {"Enemies and witnesses see less far into the dark; 0 as in the game.", "Gegner und Zeugen sehen im Dunkeln weniger weit; 0 wie im Spiel.", nullptr, nullptr},
  {"Set by the mod, not changeable while it runs.", "Von der Mod festgelegt, solange sie läuft nicht änderbar.", nullptr, nullptr},
  {"Church windows of mods glow and throw their colors into the room; 0 for none.", "Kirchenfenster von Mods leuchten farbig in den Raum; 0 für keine.", nullptr, nullptr},
  {"Rock from behind", "Fels von hinten", nullptr, nullptr},
  {"Thin rock shows rock from behind, not sky. Takes effect when a save is loaded.", "Dünner Fels zeigt von hinten Fels statt Himmel. Gilt ab dem Laden.", nullptr, nullptr},
  {"Added slopes", "Ergänzte Hänge", nullptr, nullptr},
  {"Slopes below open edges of far mountains. Takes effect when a save is loaded.", "Hänge unter offenen Kanten ferner Berge. Gilt ab dem Laden.", nullptr, nullptr},
  {"Real windows", "Echte Fenster", nullptr, nullptr},
  {"Painted windows get a room behind the pane and light up at night.", "Aufgemalte Fenster bekommen Zimmer und leuchten nachts.", nullptr, nullptr},
  {"Windows inside too", "Fenster auch innen", nullptr, nullptr},
  {"Kind of window", "Art", nullptr, nullptr},
  {"Takes effect when a save is loaded.", "Gilt ab dem nächsten Laden eines Spielstands.", nullptr, nullptr},
  {"Computed", "Gerechnet", nullptr, nullptr},
  {"Hole with pane", "Loch mit Scheibe", nullptr, nullptr},
  {"Rooms get a window where only the facade has one. Needs ray tracing.", "Räume bekommen ein Fenster, wo nur die Fassade eines hat; braucht Raytracing.", nullptr, nullptr},
  {"Minimum brightness", "Mindesthelligkeit", nullptr, nullptr},
  {"Nights and cellars never get darker than this; 0 leaves them as they are.", "Dunkler werden Nächte und Keller nie; 0 lässt sie, wie sie sind.", nullptr, nullptr},
  {"Depth of field", "Tiefenschärfe", nullptr, nullptr},
  {"Blurs the background in dialogs and cutscenes.", "Unscharfer Hintergrund in Gesprächen und Zwischensequenzen.", nullptr, nullptr},
  {"Also while playing", "Auch beim Spielen", nullptr, nullptr},
  {"Blurs the distance while playing too.", "Zeichnet auch beim Spielen die Ferne unscharf.", nullptr, nullptr},
  {"Blur strength", "Unschärfe", nullptr, nullptr},
  {"How strong the blur is.", "Wie stark die Unschärfe ist.", nullptr, nullptr},
  {"Sharpen", "Nachschärfen", nullptr, nullptr},
  {"Sharpens the picture, but not together with TAA, FSR or DLSS.", "Schärft das Bild nach, aber nicht zusammen mit TAA, FSR oder DLSS.", nullptr, nullptr},
  {"Sharpen strength", "Schärfe", nullptr, nullptr},
  {"Smooth textures", "Texturen glätten", nullptr, nullptr},
  {"Walls and ground seen from very close show no blocks, but a fine grain.", "Wände und Boden aus der Nähe ohne Klötze, dafür mit feinem Korn.", nullptr, nullptr},
  {"How strongly the picture is sharpened.",
   "So stark wird das Bild nachgeschärft.", nullptr, nullptr},
  {"Texture relief", "Relief auf Texturen", nullptr, nullptr},
  {"Gives walls and ground depth from their textures.",
   "Wände und Boden bekommen Tiefe aus ihren Texturen.", nullptr, nullptr},
  {"Normal maps", "Normalmaps", nullptr, nullptr},
  {"Surfaces catch the light in detail, if a texture pack brings normal maps.", "Mehr Details im Licht; braucht ein Texturpaket mit Normalmaps.", nullptr, nullptr},
  {"Normal map strength", "Relieftiefe", nullptr, nullptr},
  {"How deep the normal maps look.", "Wie tief die Normalmaps wirken.", nullptr, nullptr},
  {"Indirect light", "Indirektes Licht", nullptr, nullptr},
  {"Light of the sky by place, needs ray tracing. Other methods only by Gothic.ini.",
   "Himmelslicht je Ort, braucht Raytracing. Andere Verfahren nur über die Gothic.ini.", nullptr, nullptr},
  {"Off|Probe grid", "Aus|Sondengitter", nullptr, nullptr},
  {"1 Traced probes", "1 Strahlsonden", nullptr, nullptr},
  {"2 Surfels", "2 Surfel", nullptr, nullptr},
  {"4 Screen probes", "4 Bildsonden", nullptr, nullptr},
  {"Ripples", "Kräuselwellen", nullptr, nullptr},
  {"Small ripples on the water.", "Kleine Wellen auf dem Wasser.", nullptr, nullptr},
  {"Foam", "Schaum", nullptr, nullptr},
  {"Foam at the shore and on high waves.",
   "Schaum am Ufer und auf hohen Wellen.", nullptr, nullptr},
  {"Coastal waves", "Küstenwellen", nullptr, nullptr},
  {"The waves of the sea run to the shore and break there.",
   "Meereswellen laufen auf die Küste zu und brechen dort.", nullptr, nullptr},
  {"Open sea", "Offenes Meer", nullptr, nullptr},
  {"Past the edge of an island world the sea goes on to the horizon.",
   "Hinter dem Rand einer Inselwelt geht das Meer bis zum Horizont weiter.", nullptr, nullptr},
  {"Detail of distant lands", "Ferne Lande: Details", nullptr, nullptr},
  {"Haze over distant lands", "Ferne Lande: Dunst", nullptr, nullptr},
  {"How soon land is lost in the haze; near land stays clear, more leaves outlines.",
   "Wie bald Land im Dunst verschwindet; nahes bleibt klar, mehr lässt nur Umrisse.", nullptr, nullptr},
  {"High draws their land finer and with trees, low coarser and bare.",
   "Hoch zeichnet ihr Land feiner und mit Bäumen, niedrig gröber und kahl.", nullptr, nullptr},
  {"Low", "Niedrig", nullptr, nullptr},
  {"High", "Hoch", nullptr, nullptr},
  {"Far view", "Fernsicht", nullptr, nullptr},
  {"Distant lands", "Ferne Lande", nullptr, nullptr},
  {"Khorinis, the Valley of Mines and Jharkendar see each other afar.",
   "Khorinis, Minental und Jharkendar sind voneinander aus in der Ferne zu sehen.", nullptr, nullptr},
  {"How far land beyond the draw distance and the neighbouring lands are shown, in outlines.",
   "Wie weit Land hinter der Sichtweite und die Nachbarlande in Umrissen zu sehen sind.", nullptr, nullptr},
  {"Off|1 km|2 km|4 km|8 km|All", "Aus|1 km|2 km|4 km|8 km|Alles", nullptr, nullptr},
  {"Rough sea", "Seegang", nullptr, nullptr},
  {"How far the world is drawn, compared with the game's own limit.", "Wie weit die Welt gezeichnet wird, gemessen am Original.", nullptr, nullptr},
  {"Moon phases", "Mondphasen", nullptr, nullptr},
  {"The moon waxes and wanes, and thin moons give darker nights.", "Der Mond nimmt zu und ab; schmaler Mond heißt dunklere Nacht.", nullptr, nullptr},
  {"Moonlight", "Mondlicht", nullptr, nullptr},
  {"Strength of light and shadows of the moon.", "Stärke von Licht und Schatten des Mondes.", nullptr, nullptr},
  {"Day length", "Tageslänge", nullptr, nullptr},
  {"Hours from sunrise to sunset.", "Stunden von Sonnenaufgang bis Sonnenuntergang.", nullptr, nullptr},
  {"Smooth animations", "Weiche Animationen", nullptr, nullptr},
  {"Animations blend into each other instead of jumping.", "Animationen gehen weich ineinander über, statt zu springen.", nullptr, nullptr},
  {"Feet on the ground", "Füße auf dem Boden", nullptr, nullptr},
  {"Feet stand on stairs and slopes instead of floating or sinking.", "Füße stehen auf Treppen und Hängen, statt zu schweben.", nullptr, nullptr},
  {"Lean while moving", "In Kurven legen", nullptr, nullptr},
  {"Characters lean into turns, when setting off and when braking.", "Figuren legen sich in Kurven, beim Anlaufen und beim Bremsen.", nullptr, nullptr},
  {"Eye contact", "Blickkontakt", nullptr, nullptr},
  {"In a talk heads and shoulders turn to the other one.", "Im Gespräch wenden sich Kopf und Schultern dem Gegenüber zu.", nullptr, nullptr},
  {"Roll past edges", "An Kanten abrollen", nullptr, nullptr},
  {"The hero slides along walls and around corners instead of sticking.", "Der Held gleitet an Wänden und um Ecken, statt hängenzubleiben.", nullptr, nullptr},
  {"Weather pace", "Wettertempo", nullptr, nullptr},
  {"How fast clouds gather and storms come and go.", "Wie schnell Wolken aufziehen und Gewitter kommen und gehen.", nullptr, nullptr},
  {"Water", "Wasser", nullptr, nullptr},
  {"Waves, foam and ripples.", "Wellen, Schaum und Kräuselung.", nullptr, nullptr},
  {"Sky", "Himmel", nullptr, nullptr},
  {"Haze, fog and sun.", "Dunst, Nebel und Sonne.", nullptr, nullptr},
  {"Clouds", "Wolken", nullptr, nullptr},
  {"What the clouds look like.", "Wie die Wolken aussehen.", nullptr, nullptr},
  {"Weather chances", "Wetterhäufigkeit", nullptr, nullptr},
  {"How often which weather comes.", "Wie oft welches Wetter kommt.", nullptr, nullptr},
  {"All trees sway", "Alle Bäume im Sturm", nullptr, nullptr},
  {"In a gale all trees and bushes move, not only some.", "Im Sturm schwanken alle Bäume und Büsche, nicht nur manche.", nullptr, nullptr},
  {"Meadows and plants", "Wiesen und Pflanzen", nullptr, nullptr},
  {"Grass and flowers on the meadows, and how plants move.", "Gras und Blumen auf den Wiesen und wie sich Pflanzen bewegen.", nullptr, nullptr},
  {"Grass", "Gras", nullptr, nullptr},
  {"Dense grass and nettles on the meadows, made by the engine; 0 for none.", "Dichtes Gras und Brennnesseln auf den Wiesen, von der Engine erzeugt; 0 für aus.", nullptr, nullptr},
  {"Flowers", "Blumen", nullptr, nullptr},
  {"Daisies, poppies, cornflowers, buttercups, bellflowers, clover, yarrow, dandelions and more on the meadows; 0 for none.", "Gänseblümchen, Mohn, Kornblumen, Butterblumen, Glockenblumen, Klee, Schafgarbe, Löwenzahn und mehr auf den Wiesen; 0 für aus.", nullptr, nullptr},
  {"Thinning far away", "Ausdünnung in der Ferne", nullptr, nullptr},
  {"Fewer plants far off, drawn wider for it: more is faster. 100 % is the usual, 0 none.", "Weniger Pflanzen in der Ferne, dafür breiter gezeichnet: mehr ist schneller. 100 % ist üblich, 0 ohne.", nullptr, nullptr},
  {"Grass view distance", "Sichtweite des Grases", nullptr, nullptr},
  {"How far this grass and the flowers are drawn; farther costs some speed.", "Wie weit dieses Gras und die Blumen gezeichnet werden; weiter kostet etwas Leistung.", nullptr, nullptr},
  {"Wind and wet land.", "Wind und nasses Land.", nullptr, nullptr},
  {"Grass gives way", "Gras weicht aus", nullptr, nullptr},
  {"Grass and bushes bend away from characters walking through them.", "Gras und Büsche biegen sich vor Figuren zur Seite.", nullptr, nullptr},
  {"Soft clouds", "Weiche Wolken", nullptr, nullptr},
  {"3D clouds with soft rims, less white and closer to the color of the sky; 0 for none.", "3D-Wolken mit weichen Rändern, weniger weiß und näher an der Himmelsfarbe; 0 für aus.", nullptr, nullptr},
  {"Fleecy clouds", "Schäfchenwolken", nullptr, nullptr},
  {"A high sheet of many small clouds on some days; 0 for none.", "Eine hohe Schicht vieler kleiner Wolken an manchen Tagen; 0 für keine.", nullptr, nullptr},
  {"Low clouds", "Tiefe Wolken", nullptr, nullptr},
  {"Clouds over the valleys and along the horizon; 0 for none.", "Wolken über Tälern und am Horizont; 0 für keine.", nullptr, nullptr},
  {"Ground fog", "Bodennebel", nullptr, nullptr},
  {"Fog in the hollows in the morning and after rain; 0 for none.", "Nebel in Senken am Morgen und nach Regen; 0 für keinen.", nullptr, nullptr},
  {"Wet land", "Nasses Land", nullptr, nullptr},
  {"Rain leaves the land dark and glossy, with puddles.", "Regen macht das Land dunkel und glänzend, mit Pfützen.", nullptr, nullptr},
  {"Wetness strength", "Stärke der Nässe", nullptr, nullptr},
  {"How dark and glossy wet land gets and how large the puddles grow.", "Wie dunkel und glänzend nasses Land wird und wie groß die Pfützen.", nullptr, nullptr},
  {"Lying hail", "Liegender Graupel", nullptr, nullptr},
  {"Graupel stays as a thin white layer until it melts.", "Graupel bleibt als dünne weiße Schicht liegen, bis er schmilzt.", nullptr, nullptr},
  {"Prints in the hail", "Spuren im Graupel", nullptr, nullptr},
  {"Characters and animals leave their footprints in lying graupel.", "Figuren und Tiere hinterlassen ihre Spuren im liegenden Graupel.", nullptr, nullptr},
  {"Weather underfoot", "Schritte bei Wetter", nullptr, nullptr},
  {"Steps crunch on graupel and snow and splash in puddles and mud.", "Schritte knirschen auf Graupel und Schnee und platschen in Pfützen und Matsch.", nullptr, nullptr},
  {"Steaming land", "Dampfendes Land", nullptr, nullptr},
  {"Wet land steams in warm sunshine after noon; 0 for none.", "Nasses Land dampft nachmittags in warmer Sonne; 0 für keinen Dampf.", nullptr, nullptr},
  {"Fog density", "Nebeldichte", nullptr, nullptr},
  {"Thickness of fog and of the mist in rain; 0 for none.", "Dichte von Nebel und Regendunst; 0 für keinen.", nullptr, nullptr},
  {"Locate loot", "Auch Beute", nullptr, nullptr},
  {"Holding V also marks chests and bodies with loot.", "V markiert dann auch Truhen und Leichen mit Beute.", nullptr, nullptr},
  {"Loose items too", "Auch lose Sachen", nullptr, nullptr},
  {"G also picks up what lies around, and owners notice a theft.", "G sammelt auch Herumliegendes ein; Besitzer merken Diebstahl.", nullptr, nullptr},
  {"Right mouse button", "Rechte Maustaste", nullptr, nullptr},
  {"The right mouse button loots too while the weapon is put away.", "Bei weggesteckter Waffe plündert auch die rechte Maustaste.", nullptr, nullptr},
  {"Leave property", "Fremdes lassen", nullptr, nullptr},
  {"Loose items that belong to somebody stay where they are.", "Lose Gegenstände, die jemandem gehören, bleiben liegen.", nullptr, nullptr},
  {"Distance haze", "Dunst in der Ferne", nullptr, nullptr},
  {"Strength of the bluish haze far away.", "Stärke des bläulichen Dunsts in der Ferne.", nullptr, nullptr},
  {"Sun rays", "Sonnenstrahlen", nullptr, nullptr},
  {"Rays of light through trees, doors and gaps; 0 for none.", "Lichtstrahlen durch Bäume, Türen und Lücken; 0 für keine.", nullptr, nullptr},
  {"How much weather and swell raise the waves of the sea.", "Wie stark Wetter und Dünung die Meereswellen erhöhen.", nullptr, nullptr},
  {"Random weather", "Zufälliges Wetter", nullptr, nullptr},
  {"Every day brings its own weather, drawn from the shares below.", "Jeder Tag bringt sein eigenes Wetter nach den Anteilen darunter.", nullptr, nullptr},
  {"Overcast days", "Bedeckte Tage", nullptr, nullptr},
  {"Rainy days", "Regentage", nullptr, nullptr},
  {"Thunderstorms", "Gewittertage", nullptr, nullptr},
  {"Clouds from the game", "Spielwolken", nullptr, nullptr},
  {"Clouds take their shape from the sky pictures of the game.", "Die Wolken bekommen ihre Form aus den Himmelsbildern des Spiels.", nullptr, nullptr},
  {"3D clouds", "3D-Wolken", nullptr, nullptr},
  {"Clouds with height and depth, at the cost of speed.", "Wolken mit Höhe und Tiefe, was Leistung kostet.", nullptr, nullptr},
  {"Gales", "Sturmtage", nullptr, nullptr},
  {"Share of days with a storm of wind; all six together are 100 % at most.", "Anteil Sturmtage; alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"April days", "Apriltage", nullptr, nullptr},
  {"Share of days with showers and sunshine; all six together are 100 % at most.", "Anteil Apriltage mit Schauern; alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Wind strength", "Windstärke", nullptr, nullptr},
  {"How hard the wind blows; 0 for a calm.", "Wie stark der Wind weht; 0 für Windstille.", nullptr, nullptr},
  {"Foggy days", "Nebeltage", nullptr, nullptr},
  {"Share of cloudy days; all six together are 100 % at most.", "Anteil bewölkter Tage; alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Share of rainy days; all six together are 100 % at most.", "Anteil der Regentage; alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Share of days with a thunderstorm; all six together are 100 % at most.", "Anteil Gewittertage; alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {"Share of days with morning fog; all six together are 100 % at most.", "Anteil Nebeltage; alle sechs zusammen höchstens 100 %.", nullptr, nullptr},
  {" degrees", " Grad", nullptr, nullptr},
  {"Playing", "Spielen", nullptr, nullptr},
  {"Quality", "Qualität", nullptr, nullptr},
  {"Sets what costs speed all at once; each can still be changed afterwards.",
   "Stellt alles, was Leistung kostet, auf einmal ein; danach einzeln änderbar.", nullptr, nullptr},
  {"Low|Medium|High", "Niedrig|Mittel|Hoch", nullptr, nullptr},
  {"Custom|Low|Medium|High", "Eigene|Niedrig|Mittel|Hoch", nullptr, nullptr},
  {"Exact cloud shadows", "Genaue Wolkenschatten", nullptr, nullptr},
  {"The shadows of 3D clouds fall where the clouds you see stand; costs some speed.",
   "Schatten liegen dort, wo die sichtbaren 3D-Wolken stehen; kostet etwas Leistung.", nullptr, nullptr},
  {"Skip hidden clouds", "Verdeckte Wolken sparen", nullptr, nullptr},
  {"Clouds behind land are marched less often: faster, the sky differs a little.",
   "Wolken hinter dem Land seltener berechnen: schneller, Himmel leicht anders.", nullptr, nullptr},
  {"Picture and world", "Bild und Welt", nullptr, nullptr},
  {"Combat and aiming", "Kampf und Zielen", nullptr, nullptr},
  {"Bow, crossbow, sword and axe.", "Bogen, Armbrust, Schwert und Axt.", nullptr, nullptr},
  {"Light and darkness", "Licht und Dunkelheit", nullptr, nullptr},
  {"Nights, moonlight, indirect light and the length of the day.", "Nächte, Mondlicht, indirektes Licht und Tageslänge.", nullptr, nullptr},
  {"Who carries a torch at night, and when.", "Wer nachts eine Fackel trägt, und wann.", nullptr, nullptr},
  {"Traced sun shadows for shadow maps; no effect with software traced shadows.",
   "Sonnenschatten per Strahl für Schattenkarten; wirkungslos mit Software-Raytracing.", nullptr, nullptr},
  {"Flames, their light and the hot air above them.", "Flammen, ihr Licht und die heiße Luft darüber.", nullptr, nullptr},
  {"Windows and relief", "Fenster und Relief", nullptr, nullptr},
  {"Windows, church glass, relief and gaps in the rock.", "Fenster, Kirchenglas, Relief und Lücken im Fels.", nullptr, nullptr},
  {"Wind and wetness", "Wind und Nässe", nullptr, nullptr},
  {"Weather now", "Wetter jetzt", nullptr, nullptr},
  {"Start a kind of weather at once.", "Ein Wetter sofort starten.", nullptr, nullptr},
  {"Overcast", "Bewölkung", nullptr, nullptr},
  {"Rain", "Regen", nullptr, nullptr},
  {"Thunderstorm", "Gewitter", nullptr, nullptr},
  {"Gale", "Sturm", nullptr, nullptr},
  {"April weather", "Aprilwetter", nullptr, nullptr},
  {"Fog", "Nebel", nullptr, nullptr},
  {"Clouds come up within a minute and stay until switched off.", "Wolken ziehen in einer Minute auf und bleiben bis zum Abschalten.", nullptr, nullptr},
  {"Dark caves", "Dunkle Höhlen", nullptr, nullptr},
  {"Underground the light from all around goes, lamps and fires stay; 0 leaves it as it is.",
   "Unter der Erde fällt das Licht von überall weg, Lampen und Feuer bleiben; 0 lässt es, wie es ist.", nullptr, nullptr},
  {"Rain comes up within a minute, though not indoors.", "Regen zieht binnen einer Minute auf, aber nicht in Räumen.", nullptr, nullptr},
  {"A thunderstorm comes up within a minute.", "Ein Gewitter zieht binnen einer Minute auf.", nullptr, nullptr},
  {"A storm of wind comes up within a minute.", "Ein Sturm zieht binnen einer Minute auf.", nullptr, nullptr},
  {"Showers and sunshine start within a minute.", "Schauer und Sonne wechseln sich binnen einer Minute ab.", nullptr, nullptr},
  {"Fog comes up within a minute, also together with other weather.", "Nebel zieht in einer Minute auf, auch zu anderem Wetter.", nullptr, nullptr},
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
