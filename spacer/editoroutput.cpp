#include "editoroutput.h"

#include <Tempest/Log>
#include <Tempest/TextCodec>

#include <zenkit/Stream.hh>
#include <zenkit/Vfs.hh>

#include <algorithm>
#include <cctype>
#include <fstream>

#include "objects/worldedit.h"
#include "commandline.h"

using namespace Tempest;

static std::filesystem::path outRoot;
static const char*           marker = "welteditor.txt";

static bool isInside(const std::filesystem::path& path, const std::filesystem::path& dir) {
  std::error_code ec;
  auto            p = std::filesystem::weakly_canonical(path, ec);
  auto            d = std::filesystem::weakly_canonical(dir, ec);
  auto            m = std::mismatch(d.begin(), d.end(), p.begin(), p.end());
  return m.first==d.end() || (std::next(m.first)==d.end() && m.first->empty());
  }

void EditorOutput::setRoot(const std::filesystem::path& root) {
  outRoot = root;
  }

auto EditorOutput::root() -> const std::filesystem::path& {
  return outRoot;
  }

auto EditorOutput::save(WorldEdit& world) -> std::filesystem::path {
  if(outRoot.empty())
    throw std::runtime_error("no output folder (-out <folder>)");
  if(isInside(outRoot, std::filesystem::path(CommandLine::inst().rootPath())))
    throw std::runtime_error("the output folder lies inside the game");

  // Only a folder this editor has made, or an empty one: a mod folder given by mistake stays as it is
  std::error_code ec;
  const bool      known = std::filesystem::exists(outRoot/marker, ec);
  if(!known && std::filesystem::exists(outRoot, ec) && !std::filesystem::is_empty(outRoot, ec))
    throw std::runtime_error("the output folder holds files and was not made by the editor");

  const auto worlds = outRoot/"_work"/"Data"/"Worlds";
  std::filesystem::create_directories(worlds);
  std::filesystem::create_directories(outRoot/"Data");
  if(!known) {
    std::ofstream note(outRoot/marker);
    note << "Written by the OpenGothic level editor. Start the game with -overlay <this folder>.\n";
    }

  auto name = std::string(world.name());
  for(auto& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  const auto zen = worlds/name;
  // The level's file only when its objects were changed: removed land and the far lands go into a file of their own,
  // and the game reads the level as the mod has it
  const bool onlyLand = world.isLandChanged() && !world.isVobsChanged();
  if(!onlyLand)
    world.save(zen);
  const auto far  = worlds/world.farLandsFile();
  const auto text = world.farLandsText();
  if(text.empty()) {
    std::filesystem::remove(far, ec);
    } else {
    auto tmp = far;
    tmp += ".tmp";
    {
    std::ofstream out(tmp, std::ios::binary);
    out << text;
    if(!out.good())
      throw std::runtime_error("unable to write " + far.string());
    }
    std::filesystem::rename(tmp, far);
    }
  world.setSaved();
  pack(worlds);
  return onlyLand && !text.empty() ? far : zen;
  }

void EditorOutput::pack(const std::filesystem::path& worlds) {
  // A level of the same name inside an archive of the game or of a mod wins over a loose file. An archive dated
  // later than all others wins over both, so the levels are written a second time as one.
  zenkit::Vfs vfs;
  vfs.mkdir("_WORK/DATA/WORLDS");
  vfs.mount_host(worlds, "/_WORK/DATA/WORLDS", zenkit::VfsOverwriteBehavior::ALL);

  std::tm date = {};
  date.tm_year = 2037-1900;
  date.tm_mon  = 0;
  date.tm_mday = 2;

  const auto vdf = outRoot/"Data"/"welteditor.vdf";
  auto       tmp = vdf;
  tmp += ".tmp";
  {
  auto out = zenkit::Write::to(tmp);
  vfs.save(out.get(), zenkit::GameVersion::GOTHIC_2, std::mktime(&date));
  }
  std::filesystem::rename(tmp, vdf);
  }
