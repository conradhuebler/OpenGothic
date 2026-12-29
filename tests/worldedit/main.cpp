// Round trip of a level through ZenKit, the way the editor saves: load, save, load, save.
//   WorldEditTests <Data dir or mod archive>[,<more>...] <WORLD.ZEN or path> [out.zen]
//   WorldEditTests --diff <sources> <WORLD.ZEN> <edited.zen>   lists what an edit changed
// Passes when the level read back holds the same mesh, BSP tree, portals, lightmaps, objects and way net as the
// one read from the game, and when the same holds for a second generation.
#include <zenkit/Archive.hh>
#include <zenkit/Logger.hh>
#include <zenkit/Stream.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

using namespace zenkit;

static int failures = 0;
static int warnings = 0;

static void check(bool ok, const char* what) {
  if(ok)
    return;
  ++failures;
  std::printf("  FAIL: %s\n", what);
  }

template<class T>
static bool sameBytes(const std::vector<T>& a, const std::vector<T>& b) {
  return a.size()==b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size()*sizeof(T))==0);
  }

static void countVobs(const std::vector<std::shared_ptr<VirtualObject>>& list, std::map<int,size_t>& byType, size_t& total) {
  for(auto& v:list) {
    ++byType[int(v->type)];
    ++total;
    countVobs(v->children, byType, total);
    }
  }

static void flatten(const std::vector<std::shared_ptr<VirtualObject>>& list, std::vector<const VirtualObject*>& out) {
  for(auto& v:list) {
    out.push_back(v.get());
    flatten(v->children, out);
    }
  }

static std::vector<std::byte> save(const World& w, ArchiveFormat format) {
  std::vector<std::byte> out;
  auto o  = Write::to(&out);
  auto ar = WriteArchive::to(o.get(), format);
  ar->write_object("%", &w, GameVersion::GOTHIC_2);
  ar->write_header();
  return out;
  }

static std::vector<std::byte> saveVob(const VirtualObject& v) {
  std::vector<std::byte> out;
  auto o  = Write::to(&out);
  auto ar = WriteArchive::to(o.get(), ArchiveFormat::BINARY);
  ar->write_object("%", &v, GameVersion::GOTHIC_2);
  // the archive starts with a header that holds the time of day
  static const char end[] = "\nEND\n";
  auto at = std::search(out.begin(), out.end(), reinterpret_cast<const std::byte*>(end),
                        reinterpret_cast<const std::byte*>(end)+sizeof(end)-1);
  if(at!=out.end())
    out.erase(out.begin(), at);
  return out;
  }

static void compareObjects(const World& a, const World& b, size_t& na, size_t& wp, size_t& edges);

static void compare(const World& a, const World& b, bool objects = true) {
  auto& ma = a.world_mesh;
  auto& mb = b.world_mesh;
  check(sameBytes(ma.vertices, mb.vertices), "mesh vertices");
  check(ma.features.size()==mb.features.size(), "mesh vertex features (count)");
  // bit by bit: levels of mods hold normals that are not numbers, and those never compare equal as numbers
  bool   feat = ma.features.size()==mb.features.size();
  size_t nans = 0;
  for(size_t i=0; feat && i<ma.features.size(); ++i) {
    auto& x = ma.features[i];
    auto& y = mb.features[i];
    feat = std::memcmp(&x.texture, &y.texture, sizeof(x.texture))==0 && x.light==y.light &&
           std::memcmp(&x.normal, &y.normal, sizeof(x.normal))==0;
    if(x.normal.x!=x.normal.x || x.texture.x!=x.texture.x)
      ++nans;
    }
  check(feat, "mesh vertex features (uv, light, normal)");
  if(nans>0)
    std::printf("  %zu vertex features of the level are not numbers; they are kept as they are\n", nans);
  check(ma.geometry.size()==mb.geometry.size(), "mesh polygons (count)");
  check(sameBytes(ma.polygon_vertex_indices, mb.polygon_vertex_indices), "mesh polygon vertex indices");
  check(sameBytes(ma.polygon_feature_indices, mb.polygon_feature_indices), "mesh polygon feature indices");
  bool poly = ma.geometry.size()==mb.geometry.size();
  size_t portals = 0;
  for(size_t i=0; poly && i<ma.geometry.size(); ++i) {
    auto& x = ma.geometry[i];
    auto& y = mb.geometry[i];
    poly = x.material==y.material && x.lightmap==y.lightmap && x.index_count==y.index_count &&
           x.flags.is_portal==y.flags.is_portal && x.flags.is_occluder==y.flags.is_occluder &&
           x.flags.is_sector==y.flags.is_sector && x.flags.is_outdoor==y.flags.is_outdoor &&
           x.flags.is_ghost_occluder==y.flags.is_ghost_occluder && x.flags.sector_index==y.flags.sector_index &&
           x.flags.should_relight==y.flags.should_relight && x.flags.is_dynamically_lit==y.flags.is_dynamically_lit;
    if(x.flags.is_portal!=0)
      ++portals;
    }
  check(poly, "mesh polygons (material, lightmap, portal and sector flags)");
  check(ma.materials.size()==mb.materials.size(), "materials (count)");
  bool mat = ma.materials.size()==mb.materials.size();
  for(size_t i=0; mat && i<ma.materials.size(); ++i)
    mat = ma.materials[i].name==mb.materials[i].name && ma.materials[i].texture==mb.materials[i].texture &&
          ma.materials[i].group==mb.materials[i].group;
  check(mat, "materials (name, texture, group)");
  check(ma.lightmaps.size()==mb.lightmaps.size(), "lightmaps (count)");
  bool lm = ma.lightmaps.size()==mb.lightmaps.size();
  for(size_t i=0; lm && i<ma.lightmaps.size(); ++i) {
    auto& x = ma.lightmaps[i];
    auto& y = mb.lightmaps[i];
    lm = x.origin==y.origin && x.normals[0]==y.normals[0] && x.normals[1]==y.normals[1] &&
         (x.image==nullptr)==(y.image==nullptr);
    if(lm && x.image!=nullptr)
      lm = x.image->width()==y.image->width() && x.image->height()==y.image->height() &&
           x.image->format()==y.image->format() && x.image->as_rgba8(0)==y.image->as_rgba8(0);
    }
  check(lm, "lightmaps (placement and pixels)");

  auto& ba = a.world_bsp_tree;
  auto& bb = b.world_bsp_tree;
  check(ba.mode==bb.mode, "bsp mode");
  check(sameBytes(ba.polygon_indices, bb.polygon_indices), "bsp polygon indices");
  check(sameBytes(ba.leaf_polygons, bb.leaf_polygons), "bsp leaf polygons");
  check(sameBytes(ba.light_points, bb.light_points), "bsp light points");
  check(sameBytes(ba.portal_polygon_indices, bb.portal_polygon_indices), "bsp portal polygons");
  check(sameBytes(ba.leaf_node_indices, bb.leaf_node_indices), "bsp leaf nodes");
  check(ba.nodes.size()==bb.nodes.size(), "bsp nodes (count)");
  bool nodes = ba.nodes.size()==bb.nodes.size();
  for(size_t i=0; nodes && i<ba.nodes.size(); ++i) {
    auto& x = ba.nodes[i];
    auto& y = bb.nodes[i];
    nodes = x.plane==y.plane && x.bbox.min==y.bbox.min && x.bbox.max==y.bbox.max &&
            x.polygon_index==y.polygon_index && x.polygon_count==y.polygon_count &&
            x.front_index==y.front_index && x.back_index==y.back_index && x.parent_index==y.parent_index;
    }
  check(nodes, "bsp nodes (planes, boxes, links)");
  check(ba.sectors.size()==bb.sectors.size(), "bsp sectors (count)");
  bool sec = ba.sectors.size()==bb.sectors.size();
  for(size_t i=0; sec && i<ba.sectors.size(); ++i)
    sec = ba.sectors[i].name==bb.sectors[i].name && sameBytes(ba.sectors[i].node_indices, bb.sectors[i].node_indices) &&
          sameBytes(ba.sectors[i].portal_polygon_indices, bb.sectors[i].portal_polygon_indices);
  check(sec, "bsp sectors (names, nodes, portals)");

  size_t na = 0, wp = 0, edges = 0;
  if(objects)
    compareObjects(a, b, na, wp, edges);
  std::printf("  %zu polygons (%zu portal), %zu materials, %zu lightmaps, %zu bsp nodes, %zu sectors",
              ma.geometry.size(), portals, ma.materials.size(), ma.lightmaps.size(), ba.nodes.size(), ba.sectors.size());
  if(objects)
    std::printf(", %zu objects, %zu way points, %zu ways", na, wp, edges);
  std::printf("\n");
  }

static void compareObjects(const World& a, const World& b, size_t& na, size_t& wp, size_t& edges) {
  std::map<int,size_t> ta, tb;
  size_t               nb = 0;
  countVobs(a.world_vobs, ta, na);
  countVobs(b.world_vobs, tb, nb);
  check(na==nb, "objects (count)");
  check(ta==tb, "objects (count per class)");
  std::vector<const VirtualObject*> fa, fb;
  flatten(a.world_vobs, fa);
  flatten(b.world_vobs, fb);
  bool vobs = fa.size()==fb.size();
  for(size_t i=0; vobs && i<fa.size(); ++i) {
    auto& x = *fa[i];
    auto& y = *fb[i];
    vobs = x.type==y.type && x.vob_name==y.vob_name && x.position==y.position && x.rotation==y.rotation &&
           x.visual_name==y.visual_name && x.preset_name==y.preset_name && x.show_visual==y.show_visual &&
           x.cd_static==y.cd_static && x.cd_dynamic==y.cd_dynamic && x.children.size()==y.children.size() &&
           (x.visual==nullptr)==(y.visual==nullptr);
    if(!vobs)
      std::printf("  first difference at object %zu (%s)\n", i, x.vob_name.c_str());
    }
  check(vobs, "objects (class, name, place, visual, collision, children)");
  // every property ZenKit writes, object by object
  size_t differ = 0;
  for(size_t i=0; vobs && i<fa.size(); ++i) {
    if(saveVob(*fa[i])==saveVob(*fb[i]))
      continue;
    if(differ==0)
      std::printf("  first object with other properties: %zu (%s)\n", i, fa[i]->vob_name.c_str());
    ++differ;
    }
  check(differ==0, "objects (all written properties)");

  check((a.way_net==nullptr)==(b.way_net==nullptr), "way net present");
  if(a.way_net!=nullptr && b.way_net!=nullptr) {
    auto& wa = *a.way_net;
    auto& wb = *b.way_net;
    wp    = wa.points.size();
    edges = wa.edges.size();
    check(wa.points.size()==wb.points.size(), "way points (count)");
    check(wa.edges.size()==wb.edges.size(), "ways (count)");
    bool way = wa.points.size()==wb.points.size();
    for(size_t i=0; way && i<wa.points.size(); ++i)
      way = wa.points[i]->name==wb.points[i]->name && wa.points[i]->position==wb.points[i]->position &&
            wa.points[i]->direction==wb.points[i]->direction;
    check(way, "way points (name, place, direction)");
    bool edge = wa.edges.size()==wb.edges.size();
    for(size_t i=0; edge && i<wa.edges.size(); ++i)
      edge = wa.edges[i].first->name==wb.edges[i].first->name && wa.edges[i].second->name==wb.edges[i].second->name;
    check(edge, "ways (end points)");
    }
  }

static auto wayKey(const std::string& a, const std::string& b) -> std::pair<std::string,std::string> {
  return a<b ? std::make_pair(a, b) : std::make_pair(b, a);
  }

static std::string keyOf(const VirtualObject& v) {
  char buf[512];
  std::snprintf(buf, sizeof(buf), "class %d '%s' %s at %.1f %.1f %.1f", int(v.type), v.vob_name.c_str(),
                v.visual!=nullptr ? v.visual->name.c_str() : "-", v.position.x, v.position.y, v.position.z);
  return buf;
  }

// What an edit changed: the level of the game against the level the editor wrote
static void diff(const World& a, const World& b) {
  std::printf(" mesh and BSP tree, which the editor must not change\n");
  compare(a, b, false);

  std::vector<const VirtualObject*> fa, fb;
  flatten(a.world_vobs, fa);
  flatten(b.world_vobs, fb);
  std::map<std::string,int> keys;
  for(auto v:fa) {
    auto bytes = saveVob(*v);
    ++keys[keyOf(*v) + " #" + std::to_string(std::hash<std::string_view>()({reinterpret_cast<const char*>(bytes.data()), bytes.size()}))];
    }
  for(auto v:fb) {
    auto bytes = saveVob(*v);
    --keys[keyOf(*v) + " #" + std::to_string(std::hash<std::string_view>()({reinterpret_cast<const char*>(bytes.data()), bytes.size()}))];
    }
  std::printf(" objects: %zu before, %zu after\n", fa.size(), fb.size());
  size_t shown = 0;
  for(auto& [k,n]:keys) {
    if(n==0 || ++shown>40)
      continue;
    std::printf("  %s %s\n", n>0 ? "-" : "+", k.substr(0, k.rfind(" #")).c_str());
    }

  std::map<std::string,const WayPoint*> pa, pb;
  for(auto& p:a.way_net->points)
    pa[p->name] = p.get();
  for(auto& p:b.way_net->points)
    pb[p->name] = p.get();
  std::printf(" way points: %zu before, %zu after\n", pa.size(), pb.size());
  for(auto& [n,p]:pa) {
    auto it = pb.find(n);
    if(it==pb.end())
      std::printf("  - %s\n", n.c_str());
    else if(!(it->second->position==p->position) || !(it->second->direction==p->direction))
      std::printf("  ~ %s moved to %.1f %.1f %.1f\n", n.c_str(), it->second->position.x, it->second->position.y,
                  it->second->position.z);
    else if(it->second->water_depth!=p->water_depth || it->second->under_water!=p->under_water)
      std::printf("  ~ %s other water values\n", n.c_str());
    }
  for(auto& [n,p]:pb)
    if(pa.find(n)==pa.end())
      std::printf("  + %s at %.1f %.1f %.1f\n", n.c_str(), p->position.x, p->position.y, p->position.z);

  std::map<std::pair<std::string,std::string>,int> ways;
  for(auto& [l,r]:a.way_net->edges)
    ++ways[wayKey(l->name, r->name)];
  for(auto& [l,r]:b.way_net->edges)
    --ways[wayKey(l->name, r->name)];
  std::printf(" ways: %zu before, %zu after\n", a.way_net->edges.size(), b.way_net->edges.size());
  for(auto& [k,n]:ways)
    if(n!=0)
      std::printf("  %s %s - %s\n", n>0 ? "-" : "+", k.first.c_str(), k.second.c_str());
  }

int main(int argc, char** argv) {
  const bool diffMode = argc>1 && std::string_view(argv[1])=="--diff";
  if(diffMode) {
    --argc;
    ++argv;
    }
  if(argc<3 || (diffMode && argc<4)) {
    std::fprintf(stderr, "usage: WorldEditTests <Data dir or archive>[,<more>] <WORLD.ZEN or path> [out.zen]\n"
                         "       WorldEditTests --diff <Data dir or archive>[,<more>] <WORLD.ZEN> <edited.zen>\n");
    return 2;
    }
  Logger::set(LogLevel::WARNING, [](LogLevel, const char* cat, const char* msg) {
    ++warnings;
    if(warnings<=10)
      std::printf("  zenkit: [%s] %s\n", cat, msg);
    });

  Vfs         vfs;
  std::string sources = argv[1];
  for(size_t start = 0; start<=sources.size();) {
    size_t      end  = std::min(sources.find(',', start), sources.size());
    std::string item = sources.substr(start, end-start);
    start = end+1;
    if(item.empty())
      continue;
    if(std::filesystem::is_directory(item)) {
      for(auto& f:std::filesystem::directory_iterator(item)) {
        auto ext = f.path().extension().string();
        for(auto& c:ext)
          c = char(std::tolower(c));
        if(f.is_regular_file() && f.file_size()>0 && (ext==".vdf" || ext==".mod"))
          vfs.mount_disk(f.path(), VfsOverwriteBehavior::NEWER);
        }
      } else {
      vfs.mount_disk(item, VfsOverwriteBehavior::NEWER);
      }
    }

  std::unique_ptr<Read> rd;
  if(std::filesystem::exists(argv[2])) {
    rd = Read::from(std::filesystem::path(argv[2]));
    } else {
    auto node = vfs.find(argv[2]);
    if(node==nullptr) {
      std::fprintf(stderr, "not found: %s\n", argv[2]);
      return 2;
      }
    rd = node->open_read();
    }

  std::printf("%s\n", argv[2]);
  World a;
  a.load(rd.get(), GameVersion::GOTHIC_2);
  const int loadWarnings = warnings;
  if(diffMode) {
    World e;
    auto  in = Read::from(std::filesystem::path(argv[3]));
    e.load(in.get(), GameVersion::GOTHIC_2);
    diff(a, e);
    std::printf(failures==0 ? "  mesh and BSP tree unchanged\n" : "  %d checks failed\n", failures);
    return failures==0 ? 0 : 1;
    }

  auto s1 = save(a, ArchiveFormat::BINARY);
  World b;
  {
  auto in = Read::from(&s1);
  b.load(in.get(), GameVersion::GOTHIC_2);
  }
  compare(a, b);
  auto s2 = save(b, ArchiveFormat::BINARY);
  // The archive header holds the time and the lightmap images are written in the order of their addresses, so the
  // bytes of two saves differ. What can be compared is the size and the third generation.
  check(s1.size()==s2.size(), "saving the level read back gives a file of the same size");
  World c;
  {
  auto in = Read::from(&s2);
  c.load(in.get(), GameVersion::GOTHIC_2);
  }
  std::printf(" second generation\n");
  compare(b, c);

  if(argc>3) {
    auto o = Write::to(std::filesystem::path(argv[3]));
    o->write(s1.data(), s1.size());
    }
  std::printf("  written %.1f MB, warnings while reading the original: %d, while reading it back: %d\n",
              double(s1.size())/1e6, loadWarnings, warnings-loadWarnings);
  std::printf(failures==0 ? "  ok\n" : "  %d checks failed\n", failures);
  return failures==0 ? 0 : 1;
  }
