#include "lensflare.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

#include "world/world.h"
#include "resources.h"

using namespace Tempest;

namespace {
struct Flare {
  std::string fx, texture;
  float       size  = 0;
  float       alpha = 0;
  bool        glow  = false;
  };
}

static std::string upper(std::string_view s) {
  std::string ret(s);
  for(char& c:ret)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  return ret;
  }

// Not an archive that ZenKit reads: version 0, without numbers of the objects. One key=type:value in a line
static std::vector<Flare> loadFlares() {
  std::vector<Flare> ret;
  const auto* entry = Resources::vdfsIndex().find("LENSFLARE.ZEN");
  if(entry==nullptr)
    return ret;
  auto read = entry->open_read();
  read->seek(0, zenkit::Whence::END);
  std::string text(read->tell(), '\0');
  read->seek(0, zenkit::Whence::BEG);
  text.resize(read->read(text.data(), text.size()));

  std::string fx;
  for(size_t at=0; at<text.size();) {
    size_t end = text.find('\n', at);
    if(end==std::string::npos)
      end = text.size();
    const auto line  = std::string_view(text).substr(at, end-at);
    at = end+1;

    const size_t eq    = line.find('=');
    const size_t colon = line.rfind(':');
    if(eq==std::string_view::npos || colon==std::string_view::npos || colon<eq)
      continue;
    const size_t key0  = line.find_first_not_of(" \t");
    const auto   key   = line.substr(key0, eq-key0);
    auto         value = line.substr(colon+1);
    while(!value.empty() && std::isspace(static_cast<unsigned char>(value.back())))
      value.remove_suffix(1);

    if(key=="name")
      fx = upper(value);
    else if(key=="texName")
      ret.push_back({fx, upper(value)});
    else if(ret.empty() || ret.back().fx!=fx)
      continue;
    else if(key=="size")
      ret.back().size  = float(std::atof(std::string(value).c_str()));
    else if(key=="alpha")
      ret.back().alpha = float(std::atof(std::string(value).c_str()));
    else if(key=="type")
      ret.back().glow  = value!="2"; // FT_CORONA;FT_GLOW;FT_FLARE: the last wanders over the picture
    }
  return ret;
  }

LensFlare::LensFlare(Vob* parent, World& world, const zenkit::VLensFlare& vob, Flags flags)
  :Vob(parent,world,vob,flags) {
  // a flare of its own at a torch, lamp or fire: the flame is seen, no ring around it
  const auto name = upper(vob.fx);
  const bool flame = name.find("TEMPLE")!=0; // all others hang at torches, lamps and fires
  if(vob.show_visual && !flame && (flags & Flags::Carried)==Flags::None)
    glow = mkGlow(world, vob.fx, transform());
  }

PfxEmitter LensFlare::mkGlow(World& world, std::string_view fx, const Matrix4x4& at) {
  if(fx.empty())
    return PfxEmitter();
  static const auto flares = loadFlares();
  const auto name = upper(fx);
  const auto f    = std::find_if(flares.begin(), flares.end(), [&](const Flare& i){ return i.glow && i.fx==name; });
  if(f==flares.end())
    return PfxEmitter();

  auto decal = std::make_shared<zenkit::VisualDecal>();
  decal->type           = zenkit::VisualType::DECAL;
  decal->name           = f->texture;
  decal->dimension      = zenkit::Vec2(f->size*100.f, f->size*100.f); // taken as meters, the unit is not known
  decal->two_sided      = true;
  decal->alpha_func     = zenkit::AlphaFunction::ADD;
  decal->alpha_weight   = uint8_t(std::clamp(f->alpha, 0.f, 255.f));
  decal->ignore_daylight = true;

  zenkit::VirtualObject vob;
  vob.visual = decal;
  vob.sprite_camera_facing_mode = zenkit::SpriteAlignment::FULL;

  auto ret = world.addPfxView(vob);
  ret.setObjMatrix(at);
  ret.setActive(true);
  ret.setLooped(true);
  return ret;
  }

void LensFlare::moveEvent() {
  Vob::moveEvent();
  glow.setObjMatrix(transform());
  }
