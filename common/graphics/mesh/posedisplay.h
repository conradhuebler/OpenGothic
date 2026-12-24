#pragma once

#include <Tempest/Matrix4x4>
#include <Tempest/Point>

#include <zenkit/ModelAnimation.hh>

#include "resources.h"

class Pose;
class Skeleton;

// The pose a character is drawn with, built from the same animation samples as Pose but with presentation extras.
// Gameplay (hits, items, projectiles, camera, sounds, savegames) keeps reading Pose, which this class never writes.
class PoseDisplay final {
  public:
    struct Params {
      uint64_t            now    = 0;     // world time, ms
      float               dt     = 0;     // s
      bool                smooth = false; // eased transitions between animations
      };

    // bones in world space, nullptr if the pose is to be drawn as it is
    auto update(const Pose& pose, const Tempest::Matrix4x4& obj, const Params& p) -> const Tempest::Matrix4x4*;
    void reset();

  private:
    void     sample(const Pose& pose, const Params& p);
    uint64_t layerKey(const Pose& pose) const;
    uint64_t blendTime(const Pose& pose) const;

    const Skeleton*         skeleton = nullptr;
    uint64_t                key      = 0;
    uint64_t                lastTime = 0;
    uint64_t                tStart   = 0;
    uint64_t                tLen     = 0;
    bool                    valid    = false;

    zenkit::AnimationSample local [Resources::MAX_NUM_SKELETAL_NODES] = {}; // as drawn
    zenkit::Quat            offRot[Resources::MAX_NUM_SKELETAL_NODES] = {};
    Tempest::Vec3           offPos[Resources::MAX_NUM_SKELETAL_NODES] = {};
    Tempest::Matrix4x4      tr    [Resources::MAX_NUM_SKELETAL_NODES] = {};
  };
