#pragma once

#include <zenkit/vobs/Camera.hh>

#include <utility>

#include "abstracttrigger.h"

class World;
class DbgPainter;

class CsCamera : public AbstractTrigger {
  public:
    CsCamera(Vob* parent, World& world, const zenkit::VCutsceneCamera& data, Flags flags);

    bool isPlayerMovable() const;

    void debugDraw(DbgPainter& p) const;

  private:
    struct KeyFrame {
      float         time = 0;
      Tempest::Vec3 c[4] = {};
      Tempest::Vec3 forward = {0,0,1}; // where the camera of this frame looks
      zenkit::CameraMotion motionType = zenkit::CameraMotion::LINEAR;

      auto          position(float u) const -> Tempest::Vec3;
      auto          tangent (float u) const -> Tempest::Vec3;
      float         arcLength() const;
      };

    struct KbSpline {
      KbSpline() = default;
      KbSpline(const std::vector<std::shared_ptr<zenkit::VCameraTrajectoryFrame>>& frames, const float duration, std::string_view vobName);

      std::vector<KeyFrame> keyframe;
      size_t                size() const { return keyframe.size(); }
      auto                  position(const uint64_t time) const -> Tempest::Vec3;
      auto                  tangent (const uint64_t time) const -> Tempest::Vec3;
      auto                  forward (const uint64_t time) const -> Tempest::Vec3;
      auto                  segment (const uint64_t time) const -> std::pair<size_t,float>;
      };

    void onTrigger(const TriggerEvent& evt) override;
    void onUntrigger(const TriggerEvent& evt) override;
    void tick(uint64_t dt) override;

    auto position() -> Tempest::Vec3;
    auto spin(Tempest::Vec3& d) -> Tempest::PointF;
    bool isAroundPoint(const Tempest::Vec3& at) const;
    auto viewDirection(uint64_t time) const -> Tempest::Vec3;

    KbSpline posSpline     = {};
    KbSpline targetSpline  = {};

    uint64_t duration      = 0;
    uint64_t delay         = 0;
    uint64_t timeTrigger   = 0;

    bool     playerMovable = false;
    bool     autoUntrigger = false;
    bool     lookAlongPath = false;
  };
