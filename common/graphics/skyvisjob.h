#pragma once

#include "graphics/skyvis.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

// The light of the sky of one level ([PATCHES] skyLight): read from the cache, or computed beside the game the first
// time the level is seen and then written there. Until that is done there is none, and the light is drawn as before.
class SkyVisJob final {
  public:
    // geometry: SkyVis::collect, taken while the level mesh is still at hand
    SkyVisJob(std::string world, SkyVis::Geometry&& geometry);
    ~SkyVisJob();

    std::shared_ptr<const SkyVis> result() const;

  private:
    void run();

    std::string                   world;
    std::string                   shared; // [ENGINE] skyVisDir: a folder with levels computed ahead
    SkyVis::Geometry              geometry;
    mutable std::mutex            sync;
    std::shared_ptr<const SkyVis> done;
    std::atomic_bool              cancel{false};
    std::thread                   thread;
  };
