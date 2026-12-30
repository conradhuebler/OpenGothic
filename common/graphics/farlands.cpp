#include "farlands.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#include <windows.h>
// windows.h defines both as empty words, they are names here
#undef near
#undef far
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace {

std::filesystem::path executableDir() {
#if defined(__linux__)
  std::error_code ec;
  const auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
  return ec ? std::filesystem::path() : exe.parent_path();
#elif defined(_WIN32)
  std::wstring buf(MAX_PATH, L'\0');
  for(;;) {
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size()));
    if(n==0)
      return {};
    if(n<buf.size()) {
      buf.resize(n);
      return std::filesystem::path(buf).parent_path();
      }
    buf.resize(buf.size()*2);
    }
#elif defined(__APPLE__)
  uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  if(size==0)
    return {};
  std::string buf(size, '\0');
  if(_NSGetExecutablePath(buf.data(), &size)!=0)
    return {};
  std::error_code ec;
  const auto exe = std::filesystem::canonical(buf.c_str(), ec);
  return ec ? std::filesystem::path() : exe.parent_path();
#else
  return {};
#endif
  }

}

// ---- removed pieces ----

uint64_t LandEdit::keyAt(float x, float z) {
  return key(int32_t(std::floor(x/Cell)), int32_t(std::floor(z/Cell)));
  }

bool LandEdit::isOwnRemoved(uint32_t triangle) const {
  return std::binary_search(own.begin(), own.end(), triangle);
  }

bool LandEdit::isFarRemoved(uint64_t cell) const {
  return std::binary_search(far.begin(), far.end(), cell);
  }

template<class T>
static void setIn(std::vector<T>& set, std::vector<T> ids, bool removed) {
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  std::vector<T> ret;
  if(removed)
    std::set_union(set.begin(), set.end(), ids.begin(), ids.end(), std::back_inserter(ret)); else
    std::set_difference(set.begin(), set.end(), ids.begin(), ids.end(), std::back_inserter(ret));
  set = std::move(ret);
  }

void LandEdit::setOwn(const std::vector<uint32_t>& ids, bool removed) {
  setIn(own, ids, removed);
  }

void LandEdit::setFar(const std::vector<uint64_t>& cells, bool removed) {
  setIn(far, cells, removed);
  }

uint64_t LandEdit::hash() const {
  uint64_t h = 1469598103934665603ull;
  auto add = [&h](uint64_t v) {
    for(int i=0; i<8; ++i) {
      h ^= (v>>(i*8))&0xFF;
      h *= 1099511628211ull;
      }
    };
  add(own.size());
  for(auto i:own)
    add(i);
  add(far.size());
  for(auto i:far)
    add(i);
  return h;
  }

size_t LandEdit::apply(zenkit::Mesh& mesh, std::string* error) const {
  if(own.empty())
    return 0;
  auto&        p    = mesh.polygons;
  const size_t tris = p.material_indices.size();
  if(tris!=polygons || mesh.vertices.size()!=vertices) {
    if(error!=nullptr)
      *error = "removed land was marked in a level of " + std::to_string(polygons) + " triangles, this one has " +
               std::to_string(tris) + ": nothing of the level's own land is removed";
    return 0;
    }
  size_t to = 0, at = 0;
  for(size_t i=0; i<tris; ++i) {
    while(at<own.size() && own[at]<i)
      ++at;
    if(at<own.size() && own[at]==i)
      continue;
    if(to!=i) {
      p.material_indices[to] = p.material_indices[i];
      if(i<p.lightmap_indices.size())
        p.lightmap_indices[to] = p.lightmap_indices[i];
      if(i<p.flags.size())
        p.flags[to] = p.flags[i];
      for(size_t k=0; k<3; ++k) {
        p.vertex_indices[to*3+k] = p.vertex_indices[i*3+k];
        if(i*3+k<p.feature_indices.size())
          p.feature_indices[to*3+k] = p.feature_indices[i*3+k];
        }
      }
    ++to;
    }
  const size_t removed = tris-to;
  p.material_indices.resize(to);
  p.vertex_indices.resize(to*3);
  if(p.lightmap_indices.size()>=tris)
    p.lightmap_indices.resize(to);
  if(p.flags.size()>=tris)
    p.flags.resize(to);
  if(p.feature_indices.size()>=tris*3)
    p.feature_indices.resize(to*3);
  return removed;
  }

size_t LandEdit::applyFar(const BackdropMesh::Data& data, std::vector<uint32_t>& out) const {
  out.clear();
  out.reserve(data.indices.size());
  const size_t ownEnd = std::min(data.ownIndices, data.indices.size());
  out.insert(out.end(), data.indices.begin(), data.indices.begin()+ptrdiff_t(ownEnd));
  size_t removed = 0;
  for(size_t i=ownEnd; i+2<data.indices.size(); i+=3) {
    const auto& a = data.vertices[data.indices[i]];
    const auto& b = data.vertices[data.indices[i+1]];
    const auto& c = data.vertices[data.indices[i+2]];
    if(isFarRemoved((a.pos[0]+b.pos[0]+c.pos[0])/3.f, (a.pos[2]+b.pos[2]+c.pos[2])/3.f)) {
      ++removed;
      continue;
      }
    out.push_back(data.indices[i]);
    out.push_back(data.indices[i+1]);
    out.push_back(data.indices[i+2]);
    }
  return removed;
  }

size_t LandEdit::applyNear(BarrierMesh::Result& near) const {
  if(far.empty())
    return 0;
  zenkit::Mesh& mesh = near.land;
  auto&         p    = mesh.polygons;
  const size_t  tris = p.material_indices.size();
  size_t        to   = 0;
  for(size_t i=0; i<tris; ++i) {
    const auto& a = mesh.vertices[p.vertex_indices[i*3]];
    const auto& b = mesh.vertices[p.vertex_indices[i*3+1]];
    const auto& c = mesh.vertices[p.vertex_indices[i*3+2]];
    if(isFarRemoved((a.x+b.x+c.x)/3.f, (a.z+b.z+c.z)/3.f))
      continue;
    if(to!=i) {
      p.material_indices[to] = p.material_indices[i];
      if(i<p.lightmap_indices.size())
        p.lightmap_indices[to] = p.lightmap_indices[i];
      if(i<p.flags.size())
        p.flags[to] = p.flags[i];
      if(i<near.part.size())
        near.part[to] = near.part[i];
      for(size_t k=0; k<3; ++k) {
        p.vertex_indices[to*3+k] = p.vertex_indices[i*3+k];
        if(i*3+k<p.feature_indices.size())
          p.feature_indices[to*3+k] = p.feature_indices[i*3+k];
        }
      }
    ++to;
    }
  const size_t removed = tris-to;
  p.material_indices.resize(to);
  p.vertex_indices.resize(to*3);
  if(p.lightmap_indices.size()>=tris)
    p.lightmap_indices.resize(to);
  if(p.flags.size()>=tris)
    p.flags.resize(to);
  if(p.feature_indices.size()>=tris*3)
    p.feature_indices.resize(to*3);
  if(near.part.size()>=tris)
    near.part.resize(to);
  std::erase_if(near.objects, [this](const BarrierMesh::Object& o) { return isFarRemoved(o.pos[0], o.pos[2]); });
  return removed;
  }

// ---- the files ----

namespace {
struct BuiltIn final {
  const char* name;
  const char* text;
  };
const BuiltIn builtIn[] = {
#if __has_include("farlands_builtin.inc")
#include "farlands_builtin.inc"
#endif
  {nullptr, nullptr},
  };

std::string upper(std::string_view s) {
  std::string ret(s);
  for(auto& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

// whether the level has ground (no water) over the spot within 3 m of its height
bool groundAt(const zenkit::Mesh& mesh, const float at[3]) {
  const size_t tris = mesh.polygons.material_indices.size();
  for(size_t i=0; i<tris; ++i) {
    const auto* id = &mesh.polygons.vertex_indices[i*3];
    const auto& a  = mesh.vertices[id[0]];
    const auto& b  = mesh.vertices[id[1]];
    const auto& c  = mesh.vertices[id[2]];
    if(std::min({a.x,b.x,c.x})>at[0] || std::max({a.x,b.x,c.x})<at[0] ||
       std::min({a.z,b.z,c.z})>at[2] || std::max({a.z,b.z,c.z})<at[2])
      continue;
    const float d = (b.z-c.z)*(a.x-c.x) + (c.x-b.x)*(a.z-c.z);
    if(std::fabs(d)<1e-3f)
      continue;
    const float u = ((b.z-c.z)*(at[0]-c.x) + (c.x-b.x)*(at[2]-c.z))/d;
    const float v = ((c.z-a.z)*(at[0]-c.x) + (a.x-c.x)*(at[2]-c.z))/d;
    if(u<0 || v<0 || u+v>1)
      continue;
    const float y = u*a.y + v*b.y + (1.f-u-v)*c.y;
    if(std::fabs(y-at[1])>300.f)
      continue;
    const auto kind = BackdropMesh::kindOf(mesh.materials[mesh.polygons.material_indices[i]]);
    if(kind==BackdropMesh::Kind::Land || kind==BackdropMesh::Kind::Built)
      return true;
    }
  return false;
  }

// where `other` lies, seen from `from`
BackdropMesh::Place seenFrom(const BackdropMesh::Place& from, const BackdropMesh::Place& other) {
  BackdropMesh::Place back;
  back.yaw = -from.yaw;
  float p[3];
  for(int i=0; i<3; ++i)
    p[i] = other.offset[i]-from.offset[i];
  back.apply(p);
  BackdropMesh::Place ret;
  for(int i=0; i<3; ++i)
    ret.offset[i] = p[i];
  ret.yaw = other.yaw-from.yaw;
  return ret;
  }

using Families = std::vector<std::shared_ptr<const FarLands::Family>>;

struct Registry final {
  std::mutex sync;
  Families   user, folder, embedded;
  Families   retired; // spots of them may still be pointed at (Backdrop::island)
  bool       loaded = false;

  void load() {
    if(loaded)
      return;
    loaded = true;
    for(auto& i:builtIn) {
      if(i.name==nullptr)
        continue;
      auto        f = std::make_shared<FarLands::Family>();
      std::string error;
      if(FarLands::Family::parse(i.text, *f, &error)) {
        f->source = i.name;
        embedded.push_back(std::move(f));
        } else {
        std::fprintf(stderr, "far lands: %s: %s\n", i.name, error.c_str());
        }
      }
    // a folder replaces the built in files as a whole, so a file taken out of it is gone
    std::vector<std::filesystem::path> dirs;
    if(const char* env = std::getenv("OPENGOTHIC_FARLANDS"); env!=nullptr && env[0]!='\0')
      dirs.emplace_back(env);
    if(auto exe = executableDir(); !exe.empty())
      dirs.push_back(exe/"farlands");
    for(auto& dir:dirs) {
      std::error_code                    ec;
      std::vector<std::filesystem::path> files;
      for(auto& i:std::filesystem::directory_iterator(dir, ec))
        if(upper(i.path().extension().string())=="."+std::string(FarLands::Extension))
          files.push_back(i.path());
      std::sort(files.begin(), files.end());
      for(auto& file:files) {
        std::ifstream     in(file, std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        auto        f = std::make_shared<FarLands::Family>();
        std::string error;
        if(FarLands::Family::parse(text.str(), *f, &error)) {
          f->source = file.string();
          folder.push_back(std::move(f));
          } else {
          std::fprintf(stderr, "far lands: %s: %s\n", file.string().c_str(), error.c_str());
          }
        }
      if(!folder.empty())
        break;
      }
    }

  Families shipped() {
    load();
    return folder.empty() ? embedded : folder;
    }
  };

Registry& registry() {
  static Registry r;
  return r;
  }

bool isLevel(const FarLands::Level& l, const std::string& stem, const zenkit::Mesh* mesh, bool withGround) {
  if(l.world!=stem || l.ground.empty()==withGround)
    return false;
  if(l.ground.empty())
    return true;
  if(mesh==nullptr)
    return false;
  for(auto& g:l.ground)
    if(!groundAt(*mesh, g.data()))
      return false;
  return true;
  }
}

bool FarLands::Family::parse(std::string_view text, Family& out, std::string* error) {
  out = Family();
  Level* level = nullptr;
  bool   head  = false;
  int    no    = 0;
  auto fail = [&](const char* what) {
    if(error!=nullptr)
      *error = "line " + std::to_string(no) + ": " + what;
    return false;
    };
  for(size_t at=0; at<text.size(); ) {
    size_t end = text.find('\n', at);
    if(end==std::string_view::npos)
      end = text.size();
    std::string line(text.substr(at, end-at));
    at = end+1;
    ++no;
    if(auto c = line.find('#'); c!=std::string::npos)
      line.resize(c);
    while(!line.empty() && std::isspace(static_cast<unsigned char>(line.back())))
      line.pop_back();
    size_t first = 0;
    while(first<line.size() && std::isspace(static_cast<unsigned char>(line[first])))
      ++first;
    line.erase(0, first);
    if(line.empty())
      continue;
    if(!head) {
      if(line!="OpenGothic far lands 1")
        return fail("not a file of far lands (first line: OpenGothic far lands 1)");
      head = true;
      continue;
      }
    std::istringstream in(line);
    std::string        word;
    in >> word;
    if(word=="family") {
      std::getline(in >> std::ws, out.name);
      continue;
      }
    if(word=="keeps") {
      int v = 0;
      in >> v;
      out.keeps = v!=0;
      continue;
      }
    if(word=="level") {
      std::string name;
      if(!(in >> name))
        return fail("level without a name");
      out.levels.emplace_back();
      level        = &out.levels.back();
      level->world = upper(name);
      continue;
      }
    if(level==nullptr)
      return fail("expected `level <NAME>` first");
    if(word=="place") {
      auto& p = level->place;
      if(!(in >> p.offset[0] >> p.offset[1] >> p.offset[2]))
        return fail("place x y z [angle]");
      in >> p.yaw;
      level->placed = true;
      }
    else if(word=="land") {
      float x = 0, z = 0;
      if(!(in >> x >> z))
        return fail("land x z");
      if(level->lands<2) {
        level->island[level->lands][0] = x;
        level->island[level->lands][1] = z;
        if(level->lands==0) {
          level->island[1][0] = x;
          level->island[1][1] = z;
          }
        }
      ++level->lands;
      }
    else if(word=="ground" || word=="peak") {
      std::array<float,3> p = {};
      if(!(in >> p[0] >> p[1] >> p[2]))
        return fail("ground/peak x y z");
      (word=="ground" ? level->ground : level->peaks).push_back(p);
      }
    else if(word=="sea") {
      BackdropMesh::Bay::Circle c;
      if(!(in >> c.x >> c.z >> c.radius))
        return fail("sea x z radius");
      int n = 0;
      while(n<3 && level->bay.at[n].radius>0.f)
        ++n;
      if(n>=3)
        return fail("at most three circles of open sea");
      level->bay.at[n] = c;
      level->hasBay    = true;
      }
    else if(word=="keepoff") {
      if(!(in >> level->bay.keepOff))
        return fail("keepoff cm");
      level->hasBay = true;
      }
    else if(word=="open") {
      if(!(in >> level->bay.open))
        return fail("open count");
      level->hasBay = true;
      }
    else if(word=="neighbours") {
      // "neighbours none": a level that sees no other
      level->hasNeighbours = true;
      }
    else if(word=="neighbour") {
      BackdropMesh::Neighbour n;
      auto&                   p = n.place;
      if(!(in >> n.zen >> p.offset[0] >> p.offset[1] >> p.offset[2]))
        return fail("neighbour FILE.ZEN x y z [angle] [keeps]");
      n.zen = upper(n.zen);
      in >> p.yaw;
      std::string k;
      if(in.clear(), in >> k)
        n.keeps = (k=="keeps");
      level->neighbours.push_back(std::move(n));
      level->hasNeighbours = true;
      }
    else if(word=="mesh") {
      if(!(in >> level->edit.polygons >> level->edit.vertices))
        return fail("mesh triangles vertices");
      }
    else if(word=="own") {
      std::string r;
      while(in >> r) {
        unsigned long a = 0, b = 0;
        const int     n = std::sscanf(r.c_str(), "%lu-%lu", &a, &b);
        if(n<1 || (n==2 && b<a) || (n==2 && b-a>100000000ul))
          return fail("own a-b ...");
        if(n==1)
          b = a;
        for(unsigned long i=a; i<=b; ++i)
          level->edit.own.push_back(uint32_t(i));
        }
      }
    else if(word=="far") {
      long z = 0;
      if(!(in >> z))
        return fail("far z x0-x1 ...");
      std::string r;
      while(in >> r) {
        long      a = 0, b = 0;
        // "a..b": the numbers may be negative
        const int n = std::sscanf(r.c_str(), "%ld..%ld", &a, &b);
        if(n<1 || (n==2 && b<a) || (n==2 && b-a>10000000l))
          return fail("far z x0..x1 ...");
        if(n==1)
          b = a;
        for(long x=a; x<=b; ++x)
          level->edit.far.push_back(LandEdit::key(int32_t(x), int32_t(z)));
        }
      }
    else {
      return fail("unknown word");
      }
    }
  if(!head)
    return fail("not a file of far lands (first line: OpenGothic far lands 1)");
  for(auto& l:out.levels) {
    std::sort(l.edit.own.begin(), l.edit.own.end());
    l.edit.own.erase(std::unique(l.edit.own.begin(), l.edit.own.end()), l.edit.own.end());
    std::sort(l.edit.far.begin(), l.edit.far.end());
    l.edit.far.erase(std::unique(l.edit.far.begin(), l.edit.far.end()), l.edit.far.end());
    }
  return true;
  }

static void num(std::ostream& out, float v) {
  char buf[48];
  if(v==std::floor(v) && std::fabs(v)<1e9f)
    std::snprintf(buf, sizeof(buf), " %ld", long(v)); else
    std::snprintf(buf, sizeof(buf), " %.3f", double(v));
  out << buf;
  }

std::string FarLands::Family::text() const {
  std::ostringstream out;
  out << "# Far lands: which levels lie around a level, where, and which pieces of land are left out\n";
  out << "# (docs/welteditor.md). Coordinates and file names only, in cm.\n";
  out << "OpenGothic far lands 1\n";
  out << "family " << name << "\n";
  if(keeps)
    out << "keeps 1\n";
  for(auto& l:levels) {
    out << "\nlevel " << l.world << "\n";
    if(l.placed) {
      out << "  place";
      for(float v:l.place.offset)
        num(out, v);
      num(out, l.place.yaw);
      out << "\n";
      }
    for(int i=0; i<std::min(l.lands,2); ++i) {
      out << "  land";
      num(out, l.island[i][0]);
      num(out, l.island[i][1]);
      out << "\n";
      }
    for(auto& g:l.ground) {
      out << "  ground";
      for(float v:g)
        num(out, v);
      out << "\n";
      }
    for(auto& c:l.bay.at)
      if(c.radius>0.f) {
        out << "  sea";
        num(out, c.x);
        num(out, c.z);
        num(out, c.radius);
        out << "\n";
        }
    if(l.bay.keepOff>0.f) {
      out << "  keepoff";
      num(out, l.bay.keepOff);
      out << "\n";
      }
    if(l.bay.open!=3)
      out << "  open " << l.bay.open << "\n";
    if(l.hasNeighbours && l.neighbours.empty())
      out << "  neighbours none\n";
    for(auto& n:l.neighbours) {
      out << "  neighbour " << n.zen;
      for(float v:n.place.offset)
        num(out, v);
      num(out, n.place.yaw);
      if(n.keeps)
        out << " keeps";
      out << "\n";
      }
    for(auto& p:l.peaks) {
      out << "  peak";
      for(float v:p)
        num(out, v);
      out << "\n";
      }
    if(!l.edit.own.empty()) {
      out << "  mesh " << l.edit.polygons << " " << l.edit.vertices << "\n";
      size_t n = 0;
      for(size_t i=0; i<l.edit.own.size(); ) {
        size_t e = i;
        while(e+1<l.edit.own.size() && l.edit.own[e+1]==l.edit.own[e]+1)
          ++e;
        out << (n%12==0 ? (n==0 ? "  own" : "\n  own") : "") << " " << l.edit.own[i];
        if(e>i)
          out << "-" << l.edit.own[e];
        ++n;
        i = e+1;
        }
      out << "\n";
      }
    if(!l.edit.far.empty()) {
      // rows of cells, by z
      std::map<int32_t,std::vector<int32_t>> rows;
      for(auto k:l.edit.far)
        rows[LandEdit::keyZ(k)].push_back(LandEdit::keyX(k));
      for(auto& [z,xs]:rows) {
        std::sort(xs.begin(), xs.end());
        out << "  far " << z;
        for(size_t i=0; i<xs.size(); ) {
          size_t e = i;
          while(e+1<xs.size() && xs[e+1]==xs[e]+1)
            ++e;
          out << " " << xs[i];
          if(e>i)
            out << ".." << xs[e];
          i = e+1;
          }
        out << "\n";
        }
      }
    }
  return out.str();
  }

std::vector<BackdropMesh::Neighbour> FarLands::Match::neighbours() const {
  std::vector<BackdropMesh::Neighbour> ret;
  if(place==nullptr || family==nullptr)
    return ret;
  if(place->hasNeighbours)
    return place->neighbours;
  if(!place->placed)
    return ret;
  // an edition of levels that keep their names: ground a neighbour holds stays its own, in the order of the file
  for(auto& other:family->levels)
    if(&other!=place && other.placed)
      ret.push_back({other.world+".ZEN", seenFrom(place->place, other.place), family->keeps});
  return ret;
  }

FarLands::Match FarLands::find(std::string_view name, const zenkit::Mesh* level) {
  const std::string stem = upper(name);
  Families list;
  size_t   users = 0;
  {
  auto& r = registry();
  std::lock_guard<std::mutex> guard(r.sync);
  list  = r.user;
  users = list.size();
  auto s = r.shipped();
  list.insert(list.end(), s.begin(), s.end());
  }
  Match ret;
  // first the entries told by ground only they have, then those that go by the name alone
  for(bool withGround:{true,false})
    for(size_t i=0; i<list.size(); ++i)
      for(auto& l:list[i]->levels) {
        if(!isLevel(l, stem, level, withGround))
          continue;
        if(i<users && ret.user==nullptr)
          ret.user = &l;
        if(ret.place==nullptr && l.hasPlacement()) {
          ret.place  = &l;
          ret.family = list[i].get();
          }
        if(ret.edit==nullptr && (i<users || !l.edit.empty()))
          ret.edit = &l;
        }
  return ret;
  }

std::string FarLands::builtOn(const zenkit::Mesh& level) {
  Families list;
  {
  auto& r = registry();
  std::lock_guard<std::mutex> guard(r.sync);
  list = r.shipped();
  }
  // a level that shares three of four of them is that land
  auto cell = [](float x, float y, float z) {
    return std::array<long,3>{std::lround(x/10.f), std::lround(y/10.f), std::lround(z/10.f)};
    };
  std::map<std::array<long,3>,bool> have;
  for(auto& f:list)
    for(auto& l:f->levels)
      for(auto& p:l.peaks)
        have[cell(p[0],p[1],p[2])] = false;
  if(have.empty())
    return "";
  float lo[2] = {1e9f,1e9f}, hi[2] = {-1e9f,-1e9f};
  for(auto& v:level.vertices) {
    lo[0] = std::min(lo[0],v.x);
    hi[0] = std::max(hi[0],v.x);
    lo[1] = std::min(lo[1],v.z);
    hi[1] = std::max(hi[1],v.z);
    auto at = have.find(cell(v.x,v.y,v.z));
    if(at!=have.end())
      at->second = true;
    }
  for(auto& f:list)
    for(auto& l:f->levels) {
      if(l.peaks.empty())
        continue;
      int   hit = 0;
      float a[2] = {1e9f,1e9f}, b[2] = {-1e9f,-1e9f};
      for(auto& p:l.peaks) {
        hit += have[cell(p[0],p[1],p[2])] ? 1 : 0;
        a[0] = std::min(a[0],p[0]);
        b[0] = std::max(b[0],p[0]);
        a[1] = std::min(a[1],p[2]);
        b[1] = std::max(b[1],p[2]);
        }
      if(4*hit>=3*int(l.peaks.size()) && hi[0]-lo[0]<2.f*(b[0]-a[0]) && hi[1]-lo[1]<2.f*(b[1]-a[1]))
        return l.world;
      }
  return "";
  }

void FarLands::setUser(std::vector<Family> families) {
  auto& r = registry();
  std::lock_guard<std::mutex> guard(r.sync);
  r.retired.insert(r.retired.end(), r.user.begin(), r.user.end());
  r.user.clear();
  for(auto& f:families) {
    f.user = true;
    r.user.push_back(std::make_shared<const Family>(std::move(f)));
    }
  }

auto FarLands::all() -> std::vector<std::shared_ptr<const Family>> {
  auto& r = registry();
  std::lock_guard<std::mutex> guard(r.sync);
  Families list = r.user;
  auto     s    = r.shipped();
  list.insert(list.end(), s.begin(), s.end());
  return list;
  }

auto FarLands::shipped() -> std::vector<std::shared_ptr<const Family>> {
  auto& r = registry();
  std::lock_guard<std::mutex> guard(r.sync);
  return r.shipped();
  }

auto FarLands::identify(const zenkit::Mesh& level) -> std::vector<std::array<float,3>> {
  // the middle of three triangles of land one can stand on, spread over the list
  std::vector<uint32_t> land;
  const size_t          tris = level.polygons.material_indices.size();
  for(size_t i=0; i<tris; ++i) {
    const auto kind = BackdropMesh::kindOf(level.materials[level.polygons.material_indices[i]]);
    if(kind!=BackdropMesh::Kind::Land)
      continue;
    const auto* id = &level.polygons.vertex_indices[i*3];
    const auto& a  = level.vertices[id[0]];
    const auto& b  = level.vertices[id[1]];
    const auto& c  = level.vertices[id[2]];
    // flat enough and not a sliver, so the spot is found again
    const float nx = (b.y-a.y)*(c.z-a.z) - (b.z-a.z)*(c.y-a.y);
    const float ny = (b.z-a.z)*(c.x-a.x) - (b.x-a.x)*(c.z-a.z);
    const float nz = (b.x-a.x)*(c.y-a.y) - (b.y-a.y)*(c.x-a.x);
    const float l  = std::sqrt(nx*nx+ny*ny+nz*nz);
    if(l<20000.f || std::fabs(ny)<0.9f*l)
      continue;
    land.push_back(uint32_t(i));
    }
  std::vector<std::array<float,3>> ret;
  for(size_t k=1; k<=3 && !land.empty(); ++k) {
    const auto* id = &level.polygons.vertex_indices[size_t(land[land.size()*k/4])*3];
    const auto& a  = level.vertices[id[0]];
    const auto& b  = level.vertices[id[1]];
    const auto& c  = level.vertices[id[2]];
    std::array<float,3> p = {(a.x+b.x+c.x)/3.f, (a.y+b.y+c.y)/3.f, (a.z+b.z+c.z)/3.f};
    for(auto& v:p)
      v = std::round(v);
    if(groundAt(level, p.data()))
      ret.push_back(p);
    }
  return ret;
  }
