#include "gfxpack.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSaveFile>
#include <QtEndian>

#include <algorithm>
#include <map>
#include <memory>
#include <set>

#include "files.h"

using namespace GfxPack;

// An archive dated 2037 wins over every other one (common/resources.cpp), so what the target keeps is left out here
static const quint32     Stamp     = 0x72210000;
static const char        Signature[] = "PSVDSC_V2.00\n\r\n\r";

QStringList GfxPack::categories() {
  return {"plants","meshes","textures"};
  }

// STREET and SPINE are no trees, items (IT..) stay what they are
#define PLANT "(?<!S)TREE|BUSH|BAUM|BUSCH|(?<!S)PINE|TANNE|FARN|FERN|PLANT|GRASS|GRAS_|PALM|WEED|LIANA|CACTUS|WATERLIL|BLAETTER"

static bool isPlant(const QByteArray& name) {
  static const QRegularExpression re(PLANT);
  return !name.startsWith("IT") && re.match(QString::fromLatin1(name)).hasMatch();
  }

static bool isPlantTexture(const QByteArray& name) {
  static const QRegularExpression re(PLANT "|BRANCH|BARK|LEAF|LEAVES|NEEDLE");
  return !name.startsWith("IT") && re.match(QString::fromLatin1(name)).hasMatch();
  }

static QStringList filesBelow(const QString& folder, const QString& suffix = {}) {
  std::vector<std::pair<QByteArray,QString>> found;
  if(!folder.isEmpty() && QFileInfo(folder).isDir()) {
    QDirIterator it(folder,QDir::Files | QDir::Hidden | QDir::System,QDirIterator::Subdirectories);
    while(it.hasNext()) {
      const auto path = it.next();
      if(suffix.isEmpty() || path.endsWith(suffix,Qt::CaseInsensitive))
        found.push_back({path.toUtf8(),path});
      }
    }
  std::sort(found.begin(),found.end());
  QStringList ret;
  for(auto& i:found)
    ret += i.second;
  return ret;
  }

using Place = QByteArrayList;

struct Where {
  QString path;
  qint64  offset     = 0;
  qint64  size       = 0;
  bool    compressed = false;
  };

struct Entry {
  Place  place;
  qint64 offset     = 0;
  qint64 size       = 0;
  bool   compressed = false;
  };

struct Catalog {
  qint64             size  = 0;
  qint64             mtime = 0;
  quint32            stamp = 0;
  std::vector<Entry> entries;
  };

static const Catalog& catalog(const QString& path) {
  static QHash<QString,std::shared_ptr<Catalog>> known;
  const QFileInfo info(path);
  const auto      size  = info.size();
  const auto      mtime = info.lastModified().toMSecsSinceEpoch();
  auto&           ret   = known[path];
  if(ret!=nullptr && ret->size==size && ret->mtime==mtime)
    return *ret;
  ret        = std::make_shared<Catalog>();
  ret->size  = size;
  ret->mtime = mtime;

  QFile f(path);
  if(!f.open(QIODevice::ReadOnly))
    return *ret;
  const auto head = f.read(296);
  if(head.size()!=296 || head.mid(256,12)!="PSVDSC_V2.00")
    return *ret;
  const auto word   = [](const char* p) { return qFromLittleEndian<quint32>(p); };
  const auto count  = word(head.constData()+272);
  const auto offset = word(head.constData()+288);
  const auto flags  = word(head.constData()+292);
  ret->stamp = word(head.constData()+280);
  f.seek(offset==0 ? 296 : offset);
  const auto table = f.read(std::min<qint64>(qint64(count)*80,size));

  std::vector<std::pair<quint32,Place>> todo = {{0,{}}};
  std::set<quint32>                     seen;
  while(!todo.empty()) {
    auto [index,inside] = todo.back();
    todo.pop_back();
    while((qint64(index)+1)*80<=table.size() && seen.insert(index).second) {
      const char* e    = table.constData()+qint64(index)*80;
      qsizetype   len  = 64;
      while(len>0 && (e[len-1]==' ' || (e[len-1]>='\t' && e[len-1]<='\r')))
        --len;
      const auto name  = QByteArray(e,len).toUpper();
      const auto start = word(e+64);
      const auto bytes = word(e+68);
      const auto kind  = word(e+72);
      auto       place = inside;
      place += name;
      if(kind & 0x80000000)
        todo.push_back({start,place});
      else
        ret->entries.push_back({place,start,bytes,flags==0xA0});
      if(kind & 0x40000000)
        break;
      ++index;
      }
    }
  return *ret;
  }

// Archives and loose _work folders that belong together, by file name in capitals
struct Layer {
  QStringList                      archives, loose;
  std::map<QByteArray,Where>       files;  // the one the engine would take
  std::map<QByteArray,std::set<Place>> paths; // the places a name has in the virtual file system

  mutable std::unique_ptr<std::map<QByteArray,QByteArrayList>> numbered;

  Layer() = default;
  Layer(const QStringList& archives, const QStringList& loose): archives(archives), loose(loose) {
    for(auto& root:loose) {
      const QDir dir(root);
      for(auto& path:filesBelow(root)) {
        const auto size = QFileInfo(path).size();
        if(size==0)
          continue;
        Place place = {"_WORK"};
        for(auto& part:dir.relativeFilePath(path).split('/'))
          place += part.toUtf8().toUpper();
        add(place,{path,0,size,false});
        }
      }
    // the newer archive wins, of two equally old ones the later
    auto order = archives;
    std::stable_sort(order.begin(),order.end(),[](const QString& a, const QString& b) {
      return catalog(a).stamp<catalog(b).stamp;
      });
    for(auto& path:order)
      for(auto& e:catalog(path).entries)
        add(e.place,{path,e.offset,e.size,e.compressed});
    }

  void add(const Place& place, const Where& where) {
    files[place.back()] = where;
    paths[place.back()].insert(place);
    }
  bool has(const QByteArray& name) const { return files.count(name)>0; }

  // The pictures of animations and variants, by the name without the numbers
  const std::map<QByteArray,QByteArrayList>& variants() const;
  };

// "X_A12-C.TEX" becomes "X_A-C.TEX"; false if there is no number
static bool withoutNumbers(const QByteArray& name, QByteArray& out) {
  bool found = false;
  out.clear();
  for(qsizetype i=0; i<name.size(); ++i) {
    out += name[i];
    if(name[i]=='_' && i+2<name.size() && (name[i+1]=='A' || name[i+1]=='V' || name[i+1]=='C') &&
       name[i+2]>='0' && name[i+2]<='9') {
      out += name[++i];
      while(i+1<name.size() && name[i+1]>='0' && name[i+1]<='9')
        ++i;
      found = true;
      }
    }
  return found;
  }

const std::map<QByteArray,QByteArrayList>& Layer::variants() const {
  if(numbered==nullptr) {
    numbered = std::make_unique<std::map<QByteArray,QByteArrayList>>();
    QByteArray key;
    for(auto& [name,where]:files)
      if(withoutNumbers(name,key))
        (*numbered)[key] += name;
    }
  return *numbered;
  }

static QByteArray read(const Where& where) {
  QFile f(where.path);
  if(!f.open(QIODevice::ReadOnly) || !f.seek(where.offset))
    return {};
  if(!where.compressed)
    return f.read(where.size);
  // Union: length, block size, number of blocks, then each block with its own head
  const auto head = f.read(12);
  if(head.size()==12 && qFromLittleEndian<quint32>(head.constData())==quint32(where.size)) {
    QByteArray data;
    const auto blocks = qFromLittleEndian<quint32>(head.constData()+8);
    for(quint32 i=0; i<blocks; ++i) {
      const auto block = f.read(12);
      if(block.size()!=12)
        break;
      QByteArray packed(4,'\0');
      qToBigEndian(qFromLittleEndian<quint32>(block.constData()),packed.data());
      packed += f.read(qFromLittleEndian<quint32>(block.constData()+4));
      data   += qUncompress(packed);
      }
    return data;
    }
  f.seek(where.offset);
  return f.read(where.size);
  }

// Names in the VDF line of the ini of the mod, false without one
static bool iniArchives(const Mod& mod, QStringList& names) {
  if(mod.ini.isEmpty())
    return false;
  QStringList folders;
  if(!mod.overlay.isEmpty())
    folders += mod.overlay;
  for(auto i=mod.under.rbegin(); i!=mod.under.rend(); ++i)
    folders += *i;
  folders += mod.game;
  for(auto& folder:folders) {
    const auto path = Files::child(folder,{"System",mod.ini});
    if(path.isEmpty())
      continue;
    const auto ini = Files::Ini::read(path);
    if(ini.has("FILES","VDF")) {
      names = ini.value("FILES","VDF").toLower().simplified().split(' ',Qt::SkipEmptyParts);
      return true;
      }
    }
  return false;
  }

// What the mod itself brings, without the Gothic installation below it
static Layer ownLayer(const Mod& mod) {
  QStringList wanted;
  const bool  filtered = iniArchives(mod,wanted);
  const auto  listed   = [&](const QString& path) { return !filtered || wanted.contains(QFileInfo(path).fileName().toLower()); };
  if(!mod.overlay.isEmpty()) {
    QStringList order, vdfs, loose;
    QHash<QString,QString> mods;
    auto folders = mod.under; // lowest first
    folders += mod.overlay;
    for(auto& folder:folders) {
      const auto data = Files::child(folder,{"Data"});
      for(auto& path:filesBelow(data,".mod")) {
        if(!listed(path))
          continue;
        const auto name = QFileInfo(path).fileName().toLower();
        if(!mods.contains(name))
          order += name;
        mods[name] = path;
        }
      vdfs += filesBelow(data,".vdf");
      if(const auto work = Files::child(folder,{"_work"}); !work.isEmpty())
        loose += work;
      }
    QStringList archives;
    for(auto& i:order)
      archives += mods[i];
    return Layer(archives+vdfs,loose);
    }
  const auto data   = Files::child(mod.game,{"Data"});
  const bool packed = mod.ini.isEmpty() && !data.isEmpty() && !Files::child(data,{"KM_Worlds.mod"}).isEmpty();
  if(mod.ini.isEmpty() && !packed)
    return Layer();
  QStringList archives;
  for(auto& path:filesBelow(data,".mod"))
    if(packed || listed(path))
      archives += path;
  return Layer(archives,{});
  }

struct Target {
  Layer base, own;

  explicit Target(const Mod& mod) {
    const auto work = Files::child(mod.game,{"_work"});
    base = Layer(filesBelow(Files::child(mod.game,{"Data"}),".vdf"), work.isEmpty() ? QStringList() : QStringList{work});
    own  = ownLayer(mod);
    }
  bool has(const QByteArray& name) const { return base.has(name) || own.has(name); }
  const Where& winner(const QByteArray& name) const { return own.has(name) ? own.files.at(name) : base.files.at(name); }
  };

// Names a category can take from the source, by the catalogs alone
static QByteArrayList candidates(const Target& target, const Layer& source, const QString& category, bool override) {
  QByteArrayList ret;
  const auto     suffix = category=="textures" ? QByteArray(".TEX") : QByteArray(".MRM");
  for(auto& [name,where]:source.files)
    if(name.endsWith(suffix) && target.has(name) && (override || !target.own.has(name)) &&
       (category!="plants" || isPlant(name)))
      ret += name;
  return ret;
  }

QVector<Offer> GfxPack::offers(const Mod& targetMod, const QVector<Mod>& mods) {
  const Target   target(targetMod);
  const auto     cats = categories();
  QVector<Offer> ret;
  for(auto& mod:mods) {
    if(mod.key==targetMod.key)
      continue;
    const auto source = ownLayer(mod);
    if(source.files.empty() || (source.archives==target.own.archives && source.loose==target.own.loose))
      continue;
    Offer offer;
    offer.mod = mod;
    bool any = false;
    for(int i=0; i<3; ++i) {
      offer.full[i] = int(candidates(target,source,cats[i],true).size());
      offer.free[i] = int(candidates(target,source,cats[i],false).size());
      any |= offer.full[i]>0;
      }
    if(any)
      ret.push_back(offer);
    }
  return ret;
  }

// A texture and the other pictures of its animation or variants
static QByteArrayList frames(const QByteArray& name, const Layer& layer) {
  QByteArray key;
  if(!withoutNumbers(name,key))
    return layer.has(name) ? QByteArrayList{name} : QByteArrayList();
  const auto& all = layer.variants();
  const auto  i   = all.find(key);
  return i==all.end() ? QByteArrayList() : i->second;
  }

using Cache = std::map<QByteArray,std::set<QByteArray>>;

static bool isNameChar(char c) {
  return (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9') || c=='_' || c=='-';
  }

// Textures a mesh or model names, as compiled files. In the binary materials a number stands right before the name, and
// its last bytes may look like letters: the longest ending there is a texture for is the name.
static const std::set<QByteArray>& references(const Where& file, const QByteArray& name, const QVector<const Layer*>& layers,
                                              Cache& cache) {
  if(auto i = cache.find(name); i!=cache.end())
    return i->second;
  auto&      found = cache[name];
  const auto data  = read(file);
  const auto upper = data.toUpper();
  for(auto at = upper.indexOf(".TGA"); at>=0; at = upper.indexOf(".TGA",at+4)) {
    auto from = at;
    while(from>0 && isNameChar(data[from-1]))
      --from;
    if(from==at)
      continue;
    const auto texture = upper.mid(from,at-from)+"-C.TEX";
    auto       best    = texture;
    for(int i=0; i<std::min<int>(5,int(texture.size())-6); ++i) {
      const auto end = texture.mid(i);
      if(std::any_of(layers.begin(),layers.end(),[&](const Layer* l) { return !frames(end,*l).isEmpty(); })) {
        best = end;
        break;
        }
      }
    found.insert(best);
    }
  return found;
  }

// Names of the source to take, meshes only with all their textures at hand
static std::set<QByteArray> select(const Target& target, const Layer& source, const QStringList& cats, bool override) {
  std::set<QByteArray> textures, meshes;
  Cache                cache, theirs;
  const QVector<const Layer*> layers = {&source, &target.own, &target.base};
  const auto usable = [&](const QByteArray& texture) {
    return std::any_of(layers.begin(),layers.end(),[&](const Layer* l) { return !frames(texture,*l).isEmpty(); });
    };
  const auto take = [&](std::set<QByteArray>& into, const QByteArray& texture) {
    for(auto& i:frames(texture,source))
      into.insert(i);
    };

  for(const QString category:{"plants","meshes"}) {
    if(!cats.contains(category))
      continue;
    for(auto& name:candidates(target,source,category,override)) {
      const auto& refs  = references(source.files.at(name),name,layers,cache);
      bool        whole = true;
      for(auto& t:refs)
        // what the replaced mesh misses as well is no loss
        whole &= usable(t) || references(target.winner(name),name,layers,theirs).count(t)>0;
      if(!whole)
        continue;
      meshes.insert(name);
      for(auto& t:refs)
        take(textures,t);
      // a new skin for the model the target keeps
      if(category=="plants")
        for(auto& t:references(target.winner(name),name,layers,theirs))
          take(textures,t);
      }
    }
  if(cats.contains("plants"))
    for(auto& [name,where]:source.files)
      if(name.endsWith(".TEX") && target.has(name) && isPlantTexture(name))
        textures.insert(name);
  if(cats.contains("textures")) {
    // textures made for another model than the one the target shows would sit wrong
    std::set<QByteArray> changed;
    for(auto& [name,where]:source.files)
      if((name.endsWith(".MDM") || name.endsWith(".MDL") || name.endsWith(".MMB")) &&
         (!target.has(name) || read(where)!=read(target.winner(name))))
        for(auto& t:references(where,name,layers,cache))
          take(changed,t);
    for(auto& name:candidates(target,source,"textures",override))
      if(changed.count(name)==0)
        textures.insert(name);
    }
  if(!override)
    for(auto i=textures.begin(); i!=textures.end(); )
      i = target.own.has(*i) ? textures.erase(i) : std::next(i);
  meshes.insert(textures.begin(),textures.end());
  // what is the same anyway needs no copy
  for(auto i=meshes.begin(); i!=meshes.end(); )
    i = target.has(*i) && read(source.files.at(*i))==read(target.winner(*i)) ? meshes.erase(i) : std::next(i);
  return meshes;
  }

struct Folder {
  std::map<QByteArray,std::unique_ptr<Folder>> folders;
  std::map<QByteArray,Where>                   files;
  };

struct Row {
  QByteArray name;
  quint32    start = 0, size = 0, kind = 0;
  };

static bool writeVdf(const QString& path, const std::map<Place,Where>& files) {
  Folder tree;
  for(auto& [place,where]:files) {
    Folder* at = &tree;
    for(qsizetype i=0; i+1<place.size(); ++i) {
      auto& next = at->folders[place[i]];
      if(next==nullptr)
        next = std::make_unique<Folder>();
      at = next.get();
      }
    at->files[place.back()] = where;
    }

  std::vector<Row>                      table;
  std::vector<std::pair<size_t,Where>>  data;
  const auto add = [&](const auto& self, const Folder& folder) -> quint32 {
    const auto start = table.size();
    // files and folders together by name
    std::map<QByteArray,std::pair<const Folder*,const Where*>> names;
    for(auto& [name,f]:folder.folders)
      names[name] = {f.get(),nullptr};
    for(auto& [name,w]:folder.files)
      names[name] = {nullptr,&w};
    table.resize(start+names.size());
    size_t i = 0;
    for(auto& [name,what]:names) {
      const quint32 last = i+1==names.size() ? 0x40000000u : 0u;
      if(what.first!=nullptr) {
        const auto child = self(self,*what.first);
        table[start+i] = {name,child,0,0x80000000u | last};
        }
      else {
        table[start+i] = {name,0,quint32(what.second->size),last};
        data.push_back({start+i,*what.second});
        }
      ++i;
      }
    return quint32(start);
    };
  add(add,tree);

  qint64 offset = 296 + qint64(table.size())*80;
  for(auto& [index,where]:data) {
    table[index].start = quint32(offset);
    offset += where.size;
    }

  QSaveFile f(path);
  if(!f.open(QIODevice::WriteOnly))
    return false;
  const auto word = [&](quint32 v) {
    char b[4];
    qToLittleEndian(v,b);
    f.write(b,4);
    };
  f.write(QByteArray("OpenGothic graphics pack").leftJustified(256,'\x1a'));
  f.write(Signature,16);
  for(auto v:{quint32(table.size()),quint32(data.size()),Stamp,quint32(offset),quint32(296),quint32(0x50)})
    word(v);
  for(auto& i:table) {
    f.write(i.name.left(64).leftJustified(64,' '));
    for(auto v:{i.start,i.size,i.kind,quint32(0)})
      word(v);
    }
  for(auto& [index,where]:data) {
    const auto bytes = read(where);
    if(bytes.size()!=where.size || f.write(bytes)!=bytes.size())
      return false;
    }
  return f.commit();
  }

// What the pack was built from, to see whether it is still right
static QStringList stampOf(const QVector<const Layer*>& layers) {
  QStringList lines;
  for(auto layer:layers) {
    for(auto& path:layer->archives) {
      const QFileInfo i(path);
      lines += QString("archive %1 %2 %3").arg(path).arg(i.size()).arg(i.lastModified().toSecsSinceEpoch());
      }
    for(auto& root:layer->loose) {
      const auto files = filesBelow(root);
      qint64     bytes = 0, newest = 0;
      for(auto& path:files) {
        const QFileInfo i(path);
        bytes += i.size();
        newest = std::max(newest,i.lastModified().toSecsSinceEpoch());
        }
      lines += QString("loose %1 %2 %3 %4").arg(root).arg(files.size()).arg(bytes).arg(newest);
      }
    }
  return lines;
  }

bool GfxPack::prepare(const QString& folder, const Mod& targetMod, const QVector<Mod>& mods, const QJsonObject& choice,
                      QString& error) {
  const auto archive = folder+"/Data/graphics.vdf";
  const auto stamp   = folder+"/stamp.txt";
  const auto wanted  = choice["from"].toObject();

  std::vector<std::pair<QByteArray,std::pair<const Mod*,QStringList>>> sources;
  for(auto& mod:mods) {
    if(mod.key==targetMod.key)
      continue;
    QStringList cats;
    const auto  chosen = wanted[mod.key].toArray();
    for(auto& c:categories())
      if(chosen.contains(c))
        cats += c;
    if(!cats.isEmpty())
      sources.push_back({mod.key.toUtf8(),{&mod,cats}});
    }
  std::sort(sources.begin(),sources.end(),[](const auto& a, const auto& b) { return a.first<b.first; });
  if(sources.empty()) {
    QFile::remove(archive);
    QFile::remove(stamp);
    return false;
    }

  const bool   override = choice["override"].toBool();
  const Target target(targetMod);
  std::vector<std::unique_ptr<Layer>> layers;
  QVector<const Layer*> all = {&target.base, &target.own};
  QStringList lines = {"opengothic graphics pack 1", QString("override %1").arg(override ? 1 : 0)};
  for(auto& [key,source]:sources) {
    layers.push_back(std::make_unique<Layer>(ownLayer(*source.first)));
    all += layers.back().get();
    lines += QString("from %1 %2").arg(source.first->key,source.second.join(','));
    }
  const auto text = (lines+stampOf(all)).join('\n').toUtf8()+"\n";
  QByteArray before;
  if(Files::readFile(stamp,before) && before==text)
    return QFileInfo(archive).isFile();
  QFile::remove(stamp);
  QDir().mkpath(folder+"/Data");

  std::map<Place,Where> files;
  std::set<QByteArray>  taken;
  // of two sources with the same file the first one counts
  for(size_t i=0; i<sources.size(); ++i)
    for(auto& name:select(target,*layers[i],sources[i].second.second,override)) {
      if(!taken.insert(name).second)
        continue;
      // where the target has the file, or the engine might go on finding that one
      std::set<Place> places;
      for(auto* l:{&target.base,&target.own})
        if(auto p = l->paths.find(name); p!=l->paths.end())
          places.insert(p->second.begin(),p->second.end());
      if(places.empty())
        places = layers[i]->paths.at(name);
      for(auto& place:places)
        files[place] = layers[i]->files.at(name);
      }
  if(files.empty())
    QFile::remove(archive);
  else if(!writeVdf(archive,files)) {
    error = QCoreApplication::translate("Starter","Das Grafikpaket lässt sich nicht schreiben. Ist der Datenträger voll?\n%1").arg(archive);
    return false;
    }
  Files::writeFile(stamp,text);
  return !files.empty();
  }
