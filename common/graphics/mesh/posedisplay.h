#pragma once

#include <Tempest/Matrix4x4>
#include <Tempest/Point>

#include <zenkit/ModelAnimation.hh>

#include "resources.h"

class Pose;
class Skeleton;
class DynamicWorld;

// The pose a character is drawn with, built from the same animation samples as Pose but with presentation extras.
// Gameplay (hits, items, projectiles, camera, sounds, savegames) keeps reading Pose, which this class never writes.
class PoseDisplay final {
  public:
    struct Params {
      uint64_t            now    = 0;     // world time, ms
      float               dt     = 0;     // s
      bool                smooth = false; // eased transitions between animations
      const DynamicWorld* ground = nullptr; // feet stand on it; nullptr: as animated
      bool                feetDown = false; // false while jumping, swimming, climbing, lying: the correction fades out
      bool                look     = false; // head and shoulders turn to lookAt
      Tempest::Vec3       lookAt;           // eyes of the one looked at
      Tempest::Vec3       facing;           // direction of the body, horizontal, of length one
      bool                gameLook = false; // the game turns the head itself already
      bool                lean   = false; // the weight goes into turns, starts and stops
      float               leanSide = 1;   // share of the sideways lean, less where the game banks the hero itself
      };

    // bones in world space, nullptr if the pose is to be drawn as it is
    auto update(const Pose& pose, const Tempest::Matrix4x4& obj, const Params& p) -> const Tempest::Matrix4x4*;
    void reset();

  private:
    void     sample(const Pose& pose, const Params& p);
    uint64_t layerKey(const Pose& pose) const;
    uint64_t blendTime(const Pose& pose) const;

    void     aim      (const Params& p);
    void     lookTurn (size_t bone, const Params& p);
    void     leanBody (const Tempest::Matrix4x4& obj, const Params& p);
    void     placeFeet(const Tempest::Matrix4x4& obj, const Params& p);
    void     bendLeg  (size_t thigh, size_t calf, size_t foot, const Tempest::Vec3& target);
    void     turn     (size_t bone, const Tempest::Vec3& axis, float angle);

    const Skeleton*         skeleton = nullptr;
    uint64_t                key      = 0;
    uint64_t                lastTime = 0;
    uint64_t                tStart   = 0;
    uint64_t                tLen     = 0;
    bool                    valid    = false;

    struct Foot {
      float         offset = 0;           // ground under the foot above the ground the animation assumes, cm
      Tempest::Vec3 normal = {0,1,0};
      };
    size_t                  legs[2][3] = {}; // thigh, calf, foot
    bool                    hasLegs    = false;
    Foot                    feet[2];
    float                   pelvis     = 0;
    float                   ikWeight   = 0;

    size_t                  spine[2] = {size_t(-1),size_t(-1)}, neck = size_t(-1);
    float                   lookYaw = 0, lookPitch = 0; // as drawn, rad
    Tempest::Vec3           headPos;
    bool                    hasHeadPos = false;

    Tempest::Vec3           leanPos, leanVel, leanAcc, leanTilt; // tilt: axis times angle
    bool                    hasLeanPos = false;

    zenkit::AnimationSample local [Resources::MAX_NUM_SKELETAL_NODES] = {}; // as drawn
    zenkit::Quat            offRot[Resources::MAX_NUM_SKELETAL_NODES] = {};
    Tempest::Vec3           offPos[Resources::MAX_NUM_SKELETAL_NODES] = {};
    Tempest::Matrix4x4      tr    [Resources::MAX_NUM_SKELETAL_NODES] = {};
  };
