#include "skyvisjob.h"

#include <Tempest/Log>

#include "utils/workers.h"
#include "gothic.h"

using namespace Tempest;

SkyVisJob::SkyVisJob(std::string world, SkyVis::Geometry&& g)
  : world(std::move(world)), shared(Gothic::settingsGetS("ENGINE", "skyVisDir")), geometry(std::move(g)) {
  thread = std::thread([this]() {
    Workers::setThreadName("Sky light");
    try {
      run();
      }
    catch(const std::exception& e) {
      Log::e("sky light of \"", this->world, "\": ", e.what());
      }
    });
  }

SkyVisJob::~SkyVisJob() {
  cancel.store(true);
  if(thread.joinable())
    thread.join();
  }

std::shared_ptr<const SkyVis> SkyVisJob::result() const {
  std::lock_guard<std::mutex> guard(sync);
  return done;
  }

void SkyVisJob::run() {
  const uint64_t hash  = geometry.hash();
  const auto     local = SkyVis::cacheFile(world, hash);
  auto           vis   = std::make_shared<SkyVis>();
  bool           found = vis->load(local, hash);
  if(!found && !shared.empty())
    found = vis->load(std::filesystem::path(shared) / local, hash);
  if(found) {
    Log::i("Sky light: \"", world, "\" from the cache, ", vis->byteSize()/(1024*1024), " MiB");
    }
  else {
    // A level seen for the first time: coarse, with half of the cores, so that the game stays playable meanwhile
    SkyVis::Quality q = SkyVis::quick();
    q.threads = std::max(1, int(std::thread::hardware_concurrency())/2);
    SkyVis::Tracer tracer(geometry);
    SkyVis::Stats  stats;
    *vis = SkyVis::bake(geometry, tracer, q, &stats, [this]() { return cancel.load(); });
    if(cancel.load() || vis->isEmpty())
      return;
    Log::i("Sky light: \"", world, "\" computed in ", int(stats.seconds*1000.0), " ms, ", vis->byteSize()/(1024*1024), " MiB");
    if(!vis->save(local))
      Log::e("Sky light: unable to write \"", local.string(), "\"");
    }
  geometry = SkyVis::Geometry();
  std::lock_guard<std::mutex> guard(sync);
  done = std::move(vis);
  }
