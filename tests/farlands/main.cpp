// The files of the far lands (scripts/farlands, FarLands) and the pieces of land removed by hand (LandEdit), without
// the game and without its data:
//   farlands                 the shipped files give the places the engine had built in before, and removed pieces
//                            are taken out of a mesh, of the far lands and of near land
//   farlands <FILE.ZEN> <archive or folder of archives>...
//                            also: the spots that tell this level apart are found in it again
// cmake --build build --target FarLandsTests && build/opengothic/FarLandsTests
#include "farlands.h"

#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

static int failed = 0;
#define CHECK(cond) do { if(!(cond)) { std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failed; } } while(false)

// ---- what the engine had built in until the files came (common/graphics/backdropmesh.cpp), kept here to compare ----
namespace old {
struct Known final {
  const char*         stem;
  int                 family;
  BackdropMesh::Place place;
  float               island[2][2];
  BackdropMesh::Bay   bay;
  float               only[3] = {};
  bool                edition = false;
  };
constexpr BackdropMesh::Bay Harbour       = {{{-14000, -56000, 22000}}};
constexpr BackdropMesh::Bay SeaLHiver     = {{{20000, -64000, 24000}, {4000, -37000, 16000}}, 25000, 0};
constexpr BackdropMesh::Bay KeptOffLHiver = {{}, 25000};
constexpr Known known[] = {
  {"OLDWORLD",      2, {{ 42650, 3361, -74610}, 29}, {{-30103, 34428}, {  6930, 42036}}, KeptOffLHiver, {-30103, -2321, 34428}, true},
  {"NEWWORLD",      2, {{     0,    0,      0},  0}, {{ 29059,-57681}, { 82640, 29946}}, SeaLHiver,     { 29059,   116,-57681}, true},
  {"ADDONWORLD",    2, {{ 91419, 1484,  95058},  0}, {{-28121, 23623}, {  4703, -2188}}, KeptOffLHiver, {-28121, -1543, 23623}, true},
  {"NEWWORLD",      0, {{     0,    0,      0},  0}, {{ 30696,-46102}, { 82640, 29946}}, Harbour},
  {"OLDWORLD",      0, {{ 34882, 3330, -88499}, 15}, {{  6930, 42036}, {  5613, 25887}}},
  {"ADDONWORLD",    0, {{ 92938, 1424,  97148},  0}, {{  4703, -2188}, {  4703, -2188}}},
  {"MODNEWWORLD",   1, {{     0,    0,      0},  0}, {{ 30696,-46102}, { 82640, 29946}}, Harbour},
  {"MODOLDWORLD",   1, {{ 34882, 3330, -88499}, 15}, {{  6930, 42036}, {  5613, 25887}}},
  {"MODADDONWORLD", 1, {{     0,    0,      0},  0}, {{101686, 46667}, {132197, 26963}}},
  };

BackdropMesh::Place seenFrom(const Known& from, const Known& other) {
  BackdropMesh::Place back;
  back.yaw = -from.place.yaw;
  float p[3];
  for(int i=0; i<3; ++i)
    p[i] = other.place.offset[i]-from.place.offset[i];
  back.apply(p);
  BackdropMesh::Place ret;
  for(int i=0; i<3; ++i)
    ret.offset[i] = p[i];
  ret.yaw = other.place.yaw-from.place.yaw;
  return ret;
  }

// `hasGround`: what groundAt(level, from.only) said
std::vector<BackdropMesh::Neighbour> ofGame(const std::string& stem, const float (*&island)[2], BackdropMesh::Bay& bay,
                                            bool hasGround, const char** edition) {
  std::vector<BackdropMesh::Neighbour> ret;
  island = nullptr;
  bay    = BackdropMesh::Bay();
  for(auto& from:known) {
    if(stem!=from.stem)
      continue;
    if(from.edition && !hasGround)
      continue;
    island = from.island;
    bay    = from.bay;
    for(auto& other:known)
      if(other.family==from.family && &other!=&from)
        ret.push_back({std::string(other.stem)+".ZEN", seenFrom(from,other), from.edition});
    if(from.edition && edition!=nullptr)
      *edition = "L'Hiver Edition";
    break;
    }
  return ret;
  }
}

static zenkit::Material grass() {
  zenkit::Material m;
  m.name    = "GRASS";
  m.texture = "NW_NATURE_GRASS_01.TGA";
  m.group   = zenkit::MaterialGroup::EARTH;
  return m;
  }

// a level with ground at these spots and nowhere else
static zenkit::Mesh meshWith(const std::vector<std::array<float,3>>& spots) {
  zenkit::Mesh m;
  m.materials.push_back(grass());
  for(auto& s:spots) {
    const auto v = uint32_t(m.vertices.size());
    m.vertices.push_back({s[0]-100, s[1], s[2]-100});
    m.vertices.push_back({s[0]+100, s[1], s[2]-100});
    m.vertices.push_back({s[0],     s[1], s[2]+100});
    for(uint32_t k=0; k<3; ++k) {
      m.polygons.vertex_indices.push_back(v+k);
      m.polygons.feature_indices.push_back(0);
      }
    m.polygons.material_indices.push_back(0);
    m.polygons.lightmap_indices.push_back(-1);
    m.polygons.flags.emplace_back();
    }
  m.features.emplace_back();
  return m;
  }

static bool same(const BackdropMesh::Bay& a, const BackdropMesh::Bay& b) {
  return std::memcmp(a.at, b.at, sizeof(a.at))==0 && a.keepOff==b.keepOff && a.open==b.open;
  }

static void testPlaces() {
  CHECK(FarLands::shipped().size()>=3);
  size_t rows = 0;
  for(auto& from:old::known) {
    // an edition is told by its ground; the game itself has none there
    zenkit::Mesh level = from.edition ? meshWith({{from.only[0],from.only[1],from.only[2]}}) : meshWith({{1e7f,0,1e7f}});
    const float       (*island)[2]  = nullptr, (*islandOld)[2] = nullptr;
    BackdropMesh::Bay bay, bayOld;
    const char*       edition = nullptr, *editionOld = nullptr;
    const auto        now  = BackdropMesh::ofGame(from.stem, island, bay, &level, &edition);
    const auto        was  = old::ofGame(from.stem, islandOld, bayOld, from.edition, &editionOld);
    CHECK(now.size()==was.size());
    CHECK(!was.empty());
    CHECK(island!=nullptr && islandOld!=nullptr && std::memcmp(island, islandOld, sizeof(float)*4)==0);
    CHECK(same(bay,bayOld));
    CHECK((edition==nullptr)==(editionOld==nullptr));
    if(edition!=nullptr && editionOld!=nullptr)
      CHECK(std::string(edition)==editionOld);
    for(size_t i=0; i<now.size() && i<was.size(); ++i) {
      CHECK(now[i].zen==was[i].zen);
      CHECK(now[i].keeps==was[i].keeps);
      // bit for bit: the same numbers through the same sums
      CHECK(std::memcmp(now[i].place.offset, was[i].place.offset, sizeof(float)*3)==0);
      CHECK(now[i].place.yaw==was[i].place.yaw);
      }
    ++rows;
    }
  // without the level at hand only the game's own entries are found, as before
  {
  const float       (*island)[2] = nullptr, (*islandOld)[2] = nullptr;
  BackdropMesh::Bay bay, bayOld;
  const auto now = BackdropMesh::ofGame("NEWWORLD", island, bay);
  const auto was = old::ofGame("NEWWORLD", islandOld, bayOld, false, nullptr);
  CHECK(now.size()==2 && was.size()==2 && now[0].zen=="OLDWORLD.ZEN" && same(bay,bayOld));
  CHECK(BackdropMesh::ofGame("NOSUCHWORLD", island, bay).empty() && island==nullptr);
  }
  // the highest points of the game's lands, by which a level of another name is known to be built on one
  size_t peaks = 0;
  for(auto& f:FarLands::shipped())
    for(auto& l:f->levels)
      peaks += l.peaks.size();
  CHECK(peaks==34+35+31);
  {
  std::vector<std::array<float,3>> at;
  for(auto& f:FarLands::shipped())
    for(auto& l:f->levels)
      if(l.world=="OLDWORLD" && !l.peaks.empty())
        at = l.peaks;
  auto land = meshWith({});
  for(auto& p:at)
    land.vertices.push_back({p[0],p[1],p[2]});
  CHECK(BackdropMesh::builtOn(land)=="OLDWORLD");
  land.vertices.resize(land.vertices.size()/2);
  CHECK(BackdropMesh::builtOn(land).empty());
  }
  std::printf("places: %zu levels give what was built in\n", rows);
  }

static void testFile() {
  const char* text =
    "# a comment\n"
    "OpenGothic far lands 1\n"
    "family My Mod (edited)\n"
    "level myworld\n"
    "  ground 100 20 300\n"
    "  land 100 300\n"
    "  sea 1 2 3\n"
    "  keepoff 2500\n"
    "  neighbour Other.zen 1000 -20 3000.5 12 keeps\n"
    "  neighbour THIRD.ZEN 5 6 7 0\n"
    "  mesh 10 30\n"
    "  own 1-3 7\n"
    "  own 9\n"
    "  far -2 -5..-3 4 6..7\n"
    "  far 3 0\n";
  FarLands::Family f;
  std::string      error;
  CHECK(FarLands::Family::parse(text, f, &error));
  CHECK(f.name=="My Mod (edited)" && f.levels.size()==1);
  if(f.levels.size()!=1)
    return;
  auto& l = f.levels[0];
  CHECK(l.world=="MYWORLD" && l.ground.size()==1 && l.lands==1 && l.island[1][0]==100.f);
  CHECK(l.bay.at[0].radius==3.f && l.bay.keepOff==2500.f && l.hasBay);
  CHECK(l.neighbours.size()==2 && l.neighbours[0].zen=="OTHER.ZEN" && l.neighbours[0].keeps && !l.neighbours[1].keeps);
  CHECK(l.neighbours[0].place.offset[2]==3000.5f && l.neighbours[0].place.yaw==12.f);
  CHECK((l.edit.own==std::vector<uint32_t>{1,2,3,7,9}) && l.edit.polygons==10 && l.edit.vertices==30);
  CHECK(l.edit.far.size()==7 && l.edit.isFarRemoved(LandEdit::key(-4,-2)) && l.edit.isFarRemoved(LandEdit::key(0,3)));
  CHECK(!l.edit.isFarRemoved(LandEdit::key(5,-2)));
  // written and read again it is the same
  FarLands::Family g;
  CHECK(FarLands::Family::parse(f.text(), g, &error));
  CHECK(g.text()==f.text());
  CHECK(g.levels.size()==1 && g.levels[0].edit.own==l.edit.own && g.levels[0].edit.far==l.edit.far);
  CHECK(g.levels[0].edit.hash()==l.edit.hash());
  CHECK(!FarLands::Family::parse("level X\n", g, &error));
  CHECK(!FarLands::Family::parse("OpenGothic far lands 1\nlevel X\n  nonsense 1\n", g, &error) && error.find("line 3")==0);
  // cells by place: 250 cm, also left of zero
  CHECK(LandEdit::keyAt(-1.f, 260.f)==LandEdit::key(-1,1));
  CHECK(LandEdit::keyX(LandEdit::key(-7,9))==-7 && LandEdit::keyZ(LandEdit::key(-7,-9))==-9);

  // the player's file goes before the shipped one for the removed pieces, the places stay those of the shipped one
  FarLands::Family mine;
  CHECK(FarLands::Family::parse("OpenGothic far lands 1\nfamily mine\nlevel NEWWORLD\n  far 0 0..3\n", mine, &error));
  FarLands::setUser({mine});
  auto level = meshWith({{1e7f,0,1e7f}});
  auto found = FarLands::find("NEWWORLD", &level);
  CHECK(found.user!=nullptr && found.edit==found.user && found.edit->edit.far.size()==4);
  CHECK(found.place!=nullptr && found.place!=found.user && found.neighbours().size()==2);
  // and with places of its own these are taken
  CHECK(FarLands::Family::parse("OpenGothic far lands 1\nfamily mine\nlevel NEWWORLD\n  neighbour A.ZEN 1 2 3 4\n", mine, &error));
  FarLands::setUser({mine});
  found = FarLands::find("NEWWORLD", &level);
  CHECK(found.place==found.user && found.neighbours().size()==1 && found.neighbours()[0].zen=="A.ZEN");
  FarLands::setUser({});
  found = FarLands::find("NEWWORLD", &level);
  CHECK(found.user==nullptr && found.edit==nullptr && found.neighbours().size()==2);
  std::printf("file: read, written, layered\n");
  }

static void testRemove() {
  // four triangles in a row along x, each 100 wide
  std::vector<std::array<float,3>> at;
  for(int i=0; i<4; ++i)
    at.push_back({float(i)*1000.f, 50.f, 0.f});
  const auto mesh = meshWith(at);

  LandEdit e;
  e.polygons = 4;
  e.vertices = 12;
  e.setOwn({2,0,2}, true);
  CHECK((e.own==std::vector<uint32_t>{0,2}) && e.isOwnRemoved(2) && !e.isOwnRemoved(1));
  auto        cut = mesh;
  std::string error;
  CHECK(e.apply(cut, &error)==2 && error.empty());
  CHECK(cut.polygons.material_indices.size()==2 && cut.polygons.vertex_indices.size()==6);
  CHECK(cut.polygons.feature_indices.size()==6 && cut.polygons.lightmap_indices.size()==2 && cut.polygons.flags.size()==2);
  // what is left are the second and the fourth, in their order
  CHECK(cut.polygons.vertex_indices[0]==3 && cut.polygons.vertex_indices[3]==9);
  CHECK(cut.vertices.size()==mesh.vertices.size());
  // taken back
  e.setOwn({0}, false);
  cut = mesh;
  CHECK(e.apply(cut)==1 && cut.polygons.vertex_indices[0]==0 && cut.polygons.vertex_indices[3]==3);
  // marked in another mesh: nothing is removed
  e.polygons = 5;
  cut = mesh;
  CHECK(e.apply(cut, &error)==0 && !error.empty() && cut.polygons.material_indices.size()==4);

  // far lands: the first triangle is the level's own stand-in and stays, of the others the one in a removed cell goes
  BackdropMesh::Data data;
  for(int t=0; t<3; ++t)
    for(int k=0; k<3; ++k) {
      BackdropMesh::Vertex v;
      v.pos[0] = float(t)*1000.f + (k==1 ? 90.f : 0.f);
      v.pos[2] = k==2 ? 90.f : 0.f;
      data.vertices.push_back(v);
      data.indices.push_back(uint32_t(t*3+k));
      }
  data.ownIndices = 3;
  LandEdit far;
  far.setFar({LandEdit::keyAt(30.f,30.f), LandEdit::keyAt(1030.f,30.f)}, true);
  std::vector<uint32_t> indices;
  CHECK(far.applyFar(data, indices)==1);
  CHECK((indices==std::vector<uint32_t>{0,1,2, 6,7,8}));
  far.setFar({LandEdit::keyAt(1030.f,30.f)}, false);
  CHECK(far.applyFar(data, indices)==0 && indices==data.indices);

  // near land of a neighbour and its trees
  BarrierMesh::Result near;
  near.land = mesh;
  near.part = {0,1,2,0};
  near.objects.resize(2);
  near.objects[0].pos[0] = 1010.f;
  near.objects[1].pos[0] = 2010.f;
  LandEdit cells;
  cells.setFar({LandEdit::keyAt(1000.f,-33.f), LandEdit::keyAt(1010.f,0.f)}, true);
  CHECK(cells.applyNear(near)==1);
  CHECK(near.land.polygons.material_indices.size()==3 && (near.part==std::vector<uint8_t>{0,2,0}));
  CHECK(near.objects.size()==1 && near.objects[0].pos[0]==2010.f);
  std::printf("removed pieces: own land, far land, near land\n");
  }

static void testLevel(int argc, const char** argv) {
  zenkit::Vfs vfs;
  for(int i=2; i<argc; ++i) {
    std::filesystem::path p(argv[i]);
    std::error_code       ec;
    if(std::filesystem::is_directory(p, ec)) {
      for(auto& f:std::filesystem::directory_iterator(p, ec)) {
        auto ext = f.path().extension().string();
        for(auto& c:ext)
          c = char(std::tolower(static_cast<unsigned char>(c)));
        if(ext==".vdf" || ext==".mod")
          vfs.mount_disk(f.path(), zenkit::VfsOverwriteBehavior::NEWER);
        }
      } else {
      vfs.mount_disk(p, zenkit::VfsOverwriteBehavior::NEWER);
      }
    }
  auto* node = vfs.find(argv[1]);
  if(node==nullptr) {
    std::printf("FAILED: %s not found\n", argv[1]);
    ++failed;
    return;
    }
  zenkit::World world;
  auto          read = node->open_read();
  world.load(read.get(), zenkit::GameVersion::GOTHIC_2);
  auto&        mesh = world.world_mesh;
  const size_t tris = mesh.polygons.material_indices.size();

  std::string stem = std::filesystem::path(argv[1]).stem().string();
  const float       (*island)[2] = nullptr;
  BackdropMesh::Bay bay;
  const char*       edition = nullptr;
  const auto        list    = BackdropMesh::ofGame(stem, island, bay, &mesh, &edition);
  std::printf("%s: %zu triangles, %zu neighbours%s%s\n", argv[1], tris, list.size(), edition!=nullptr ? ", " : "",
              edition!=nullptr ? edition : "");
  for(auto& n:list)
    std::printf("  %s at %g %g %g, %g degrees%s\n", n.zen.c_str(), n.place.offset[0], n.place.offset[1], n.place.offset[2],
                n.place.yaw, n.keeps ? ", keeps its ground" : "");

  // a file made for this level finds it again, and no other level of that name without its ground
  FarLands::Family mine;
  mine.name = "test";
  mine.levels.emplace_back();
  auto& l  = mine.levels.back();
  l.world  = stem;
  for(auto& c:l.world)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  l.ground = FarLands::identify(mesh);
  CHECK(l.ground.size()==3);
  l.edit.polygons = uint32_t(tris);
  l.edit.vertices = uint32_t(mesh.vertices.size());
  std::vector<uint32_t> ids;
  for(uint32_t i=0; i<tris; i+=7)
    ids.push_back(i);
  l.edit.setOwn(ids, true);
  FarLands::Family read2;
  CHECK(FarLands::Family::parse(mine.text(), read2));
  FarLands::setUser({read2});
  auto found = FarLands::find(stem, &mesh);
  CHECK(found.user!=nullptr && found.edit==found.user);
  auto other = meshWith({{1e7f,0,1e7f}});
  CHECK(FarLands::find(stem, &other).user==nullptr);
  if(found.edit!=nullptr) {
    auto cut = mesh;
    CHECK(found.edit->edit.apply(cut)==ids.size());
    CHECK(cut.polygons.material_indices.size()==tris-ids.size());
    // every seventh is gone, the others are there in their order
    bool same = true;
    for(size_t i=0, to=0; i<tris && same; ++i) {
      if(i%7==0)
        continue;
      for(size_t k=0; k<3; ++k)
        same = same && cut.polygons.vertex_indices[to*3+k]==mesh.polygons.vertex_indices[i*3+k];
      same = same && cut.polygons.material_indices[to]==mesh.polygons.material_indices[i];
      ++to;
      }
    CHECK(same);
    std::printf("  told apart by %zu spots; %zu of %zu triangles removed, the rest unchanged\n", l.ground.size(), ids.size(), tris);
    }
  FarLands::setUser({});
  }

int main(int argc, const char** argv) {
  testPlaces();
  testFile();
  testRemove();
  if(argc>2)
    testLevel(argc, argv);
  if(failed!=0) {
    std::printf("%d checks failed\n", failed);
    return 1;
    }
  std::printf("ok\n");
  return 0;
  }
