#include <QAbstractButton>
#include <QComboBox>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QSlider>
#include <QTemporaryDir>
#include <QTest>

#include "src/files.h"
#include "ui/gothicpage.h"
#include "ui/mainwindow.h"
#include "ui/settingspage.h"
#include "ui/store.h"

// The pages and what they write, with a made-up game and a shell script as engine
class WindowTest : public QObject {
  Q_OBJECT
  private slots:
    void init();
    void cleanup();

    void settingsKeepForeignChanges();
    void weatherStaysWithinHundred();
    void qualityPreset();
    void gameEndsWithError();
    void gameSettingsOnlyWhenPinned();
    void engineMissing();
    void backupComesBack();
    void brokenConfigIsKept();
    void packagePathIsNotKept();
    void rtf();
    void windowWaitsForGame();
    void graphicsOfAnotherMod();

  private:
    QString     path(const QString& name) const { return dir->filePath(name); }
    void        write(const QString& name, const QByteArray& data);
    void        engine(const QByteArray& script);
    QJsonObject config() const;
    QJsonValue  saved(const QString& group, const QString& key) const { return config()[group].toObject()[key]; }

    std::unique_ptr<QTemporaryDir> dir;
  };

template<class T>
static T* row(QWidget& page, const QString& tip) {
  for(auto i:page.findChildren<QWidget*>())
    if(i->toolTip()==tip)
      return i->findChild<T*>();
  return nullptr;
  }

static const Options::Page& page(const QString& name) {
  for(auto& i:Options::pages())
    if(name==QLatin1String(i.icon))
      return i;
  qFatal("no such page");
  }

void WindowTest::write(const QString& name, const QByteArray& data) {
  QVERIFY(QDir().mkpath(QFileInfo(path(name)).path()));
  QVERIFY(Files::writeFile(path(name),data));
  }

void WindowTest::engine(const QByteArray& script) {
  write("engine","#!/bin/sh\n"+script);
  QFile::setPermissions(path("engine"),QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
  }

QJsonObject WindowTest::config() const {
  QByteArray data;
  Files::readFile(Config::path(),data);
  return QJsonDocument::fromJson(data).object();
  }

void WindowTest::init() {
  dir = std::make_unique<QTemporaryDir>();
  qputenv("HOME",dir->path().toUtf8());
  qputenv("XDG_CONFIG_HOME",path("config").toUtf8());
  write("Gothic II/Data/Worlds.vdf","");
  write("Gothic II/System/Gothic.ini","");
  engine("exit 0\n");
  const QJsonObject cfg = {{"binary",path("engine")}, {"workdir",path("work")}, {"games",QJsonArray{path("Gothic II")}}};
  write("config/opengothic/modstarter.json",QJsonDocument(cfg).toJson());
  }

void WindowTest::cleanup() {
  dir.reset();
  }

void WindowTest::settingsKeepForeignChanges() {
  Store        store;
  SettingsPage view(store,page("graphics"));
  auto         bloom = row<QAbstractButton>(view,"[PATCHES] bloom");
  auto         glow  = row<QSlider>(view,"[PATCHES] bloomStrength");
  QVERIFY(!bloom->isChecked() && !glow->isEnabled());

  // the other starter is open too
  auto cfg = config();
  cfg["patches"] = QJsonObject{{"sharpen",true}};
  cfg["later"]   = 1;
  QTest::qWait(20);
  write("config/opengothic/modstarter.json",QJsonDocument(cfg).toJson());

  bloom->click();
  QVERIFY(glow->isEnabled());
  glow->setValue(glow->value()+1);
  QCOMPARE(saved("patches","bloom").toBool(),true);
  QCOMPARE(saved("patches","sharpen").toBool(),true);
  QCOMPARE(saved("values","bloomStrength").toInt(),35);
  QCOMPARE(config()["later"].toInt(),1);
  QVERIFY(row<QAbstractButton>(view,"[PATCHES] sharpen")->isChecked());
  }

void WindowTest::weatherStaysWithinHundred() {
  Store        store;
  SettingsPage view(store,page("sky"));
  store.change([](Config& cfg) { cfg.setPatch("weather",true); });
  auto rain = row<QSlider>(view,"[PATCHES] weatherRain");
  rain->setValue(rain->maximum());
  QCOMPARE(saved("values","weatherRain").toInt(),45); // six kinds, gales take 5 %, April 10 %
  }

void WindowTest::qualityPreset() {
  Store        store;
  SettingsPage view(store,page("graphics"));
  auto         quality = view.findChild<QComboBox*>("quality");
  auto         bloom   = row<QAbstractButton>(view,"[PATCHES] bloom");
  QVERIFY(quality!=nullptr);
  QCOMPARE(quality->currentIndex(),0); // the defaults are none of the three

  store.change([](Config& cfg) { cfg.setValue("sunRays",150); });
  emit quality->activated(3);
  QCOMPARE(quality->currentIndex(),3);
  QVERIFY(bloom->isChecked());
  QCOMPARE(saved("values","sunRays").toInt(),150);
  QCOMPARE(saved("light","*").toInt(),3);
  bloom->click();
  QCOMPARE(quality->currentIndex(),0);
  }

void WindowTest::gameEndsWithError() {
  engine("echo no vulkan\nsed -i s/bloom=0/bloom=1.000000/ Gothic.ini\nexit 3\n");
  Store      store;
  QSignalSpy crashed(&store,&Store::crashed);
  store.start(store.mods().front());
  QVERIFY(store.isRunning());
  QVERIFY(crashed.wait());
  QVERIFY(crashed[0][1].toString().contains("3"));
  QVERIFY(!store.isRunning());
  // changed in the menu of the game
  QCOMPARE(saved("patches","bloom").toBool(),true);
  QByteArray log;
  QVERIFY(Files::readFile(path("work/gothic-ii/console.log"),log));
  QCOMPARE(log,"no vulkan\n");
  }

void WindowTest::gameSettingsOnlyWhenPinned() {
  write("Gothic II/System/Gothic.ini","[GAME]\nsubTitles=0\nenableMouse=0\n[SOUND]\nmusicVolume=0.8\n");
  Store      store;
  GothicPage view(store);
  auto       titles = view.findChild<QAbstractButton*>("pin:GAME.subTitles");
  QVERIFY(titles!=nullptr && !titles->isChecked());

  const auto value = [&](const char* tip) { return row<QAbstractButton>(view,tip); };
  QVERIFY(!value("[GAME] subTitles")->isChecked());
  // the engine writes its own default here, the Gothic.ini of the game does not count
  QVERIFY(value("[GAME] enableMouse")->isChecked());
  QCOMPARE(row<QSlider>(view,"[SOUND] musicVolume")->value(),80);

  store.start(store.mods().front());
  QTRY_VERIFY(!store.isRunning());
  const auto ini = [&]() { return Files::Ini::read(path("work/gothic-ii/Gothic.ini")); };
  QVERIFY(!ini().has("GAME","subTitles") && !ini().has("SOUND","musicVolume"));

  // setting a value pins it
  value("[GAME] subTitles")->click();
  QVERIFY(titles->isChecked());
  QCOMPARE(config()["gothic"].toObject()["GAME.subTitles"].toString(),"1");
  store.start(store.mods().front());
  QTRY_VERIFY(!store.isRunning());
  QCOMPARE(ini().value("GAME","subTitles"),"1");

  titles->click();
  QVERIFY(!config().contains("gothic"));
  }

void WindowTest::engineMissing() {
  QFile::remove(path("engine"));
  Store      store;
  QSignalSpy failed(&store,&Store::failed);
  store.start(store.mods().front());
  QCOMPARE(failed.size(),1);
  QVERIFY(failed[0][1].toString().contains(path("engine")));
  QVERIFY(!QFileInfo::exists(path("work")));
  }

void WindowTest::backupComesBack() {
  const auto work = path("work/gothic-ii");
  const auto save = [&](const QByteArray& text, int time) {
    write("work/gothic-ii/save_slot_1.sav",text);
    QFile f(work+"/save_slot_1.sav");
    QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::fromSecsSinceEpoch(time),QFile::FileModificationTime));
    };
  // full, so that the backup wanted is the one that has to go
  for(int i=0; i<30; ++i) {
    save(QByteArray::number(i),1700000000+i);
    QVERIFY(Starter::backupSaves(work));
    }
  save("now",1800000000);
  QCOMPARE(Starter::backups(work).size(),30);
  QVERIFY(Starter::restoreBackup(work,Starter::backups(work).back()));
  QByteArray data;
  QVERIFY(Files::readFile(work+"/save_slot_1.sav",data));
  QCOMPARE(data,"0");
  QVERIFY(Files::readFile(Starter::backups(work).front().path,data));
  QCOMPARE(data,"now");
  }

void WindowTest::brokenConfigIsKept() {
  write("config/opengothic/modstarter.json","{ broken");
  Store      store;
  QSignalSpy failed(&store,&Store::failed);
  QVERIFY(failed.wait());
  store.change([](Config& cfg) { cfg.setPatch("bloom",true); });
  QByteArray data;
  QVERIFY(Files::readFile(Config::path()+".broken",data));
  QCOMPARE(data,"{ broken");
  QCOMPARE(saved("patches","bloom").toBool(),true);
  }

void WindowTest::graphicsOfAnotherMod() {
  // a loose texture of the game, and a mod of one's own with another one
  write("Gothic II/_work/Data/Textures/_compiled/BARK-C.TEX","old");
  write("work/mods/trees/_work/Data/Textures/_compiled/BARK-C.TEX","new");
  write("work/mods/trees/System/Trees.ini","[INFO]\nTitle=Trees\n[SETTINGS]\nWORLD=x\n");
  MainWindow win;
  win.show();
  auto check = win.findChild<QAbstractButton*>("gfx:trees:textures");
  QVERIFY(check!=nullptr);
  check->click();
  QCOMPARE(config()["graphics"].toObject()["gothic-ii"].toObject()["from"].toObject()["trees"].toArray(),QJsonArray{"textures"});
  win.findChild<QAbstractButton*>("start")->click();
  QTRY_VERIFY(QFileInfo(path("work/gothic-ii/gfxpack/Data/graphics.vdf")).isFile());
  }

void WindowTest::windowWaitsForGame() {
  engine("sleep 0.5\n");
  MainWindow win;
  win.show();
  auto start = win.findChild<QAbstractButton*>("start");
  QVERIFY(start!=nullptr && start->isEnabled());
  start->click();
  QVERIFY(!start->isEnabled());
  win.close();
  QVERIFY(!win.isVisible());
  QTRY_VERIFY(start->isEnabled());
  }

void WindowTest::packagePathIsNotKept() {
  // as if the starter ran out of a mounted AppImage
  QDir package(QCoreApplication::applicationDirPath());
  QVERIFY(package.cdUp());
  const auto before = qgetenv("APPDIR");
  qputenv("APPDIR",package.path().toUtf8());

  Config cfg;
  QVERIFY(cfg.load());
  cfg.binary = QCoreApplication::applicationFilePath();
  QVERIFY(cfg.save());
  QVERIFY(!config().contains("binary"));
  // an engine from elsewhere stays chosen
  cfg.binary = path("engine");
  QVERIFY(cfg.save());
  QCOMPARE(config()["binary"].toString(),path("engine"));
  qputenv("APPDIR",before);
  }

void WindowTest::rtf() {
  QCOMPARE(Files::fromRtf("{\\rtf1\\ansi\\ansicpg1252{\\fonttbl{\\f0 Arial;}}\\pard gro\\'dfe \\b Abenteuer\\b0\\par Viel Spa\xDF!\\par}"),
           QString("große Abenteuer\nViel Spaß!"));
  QCOMPARE(Files::fromRtf("Nur Text"),QString("Nur Text"));
  }

QTEST_MAIN(WindowTest)
#include "window.moc"
