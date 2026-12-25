#pragma once

#include <Tempest/Point>
#include <vector>
#include <string>
#include <zenkit/Misc.hh>

class LightSource final {
  public:
    LightSource();

    // What burns at the place of the light. The world gives a candle and a camp fire ranges of the same size, and the
    // range alone sets how bright a light is; so the brightness of flames follows from their kind, see LightGroup
    enum class Flame : uint8_t {
      None,
      Candle,
      Lamp,
      Torch,
      Campfire,
      Baked, // no flame: a light the world had baked into its walls, to stand for the lamps of a room
      };
    void                 setFlame(Flame f, float size) { flameKind = f; flameSz = size; }
    Flame                flame()     const { return flameKind; }
    float                flameSize() const { return flameSz;   }
    // Hot air above the flame of the light (HeatHaze): 0 for none, 1 for a camp fire. Lights of spells have no flame
    // kind; their hot air comes from their particles
    float                heat() const;
    // The foot of the hot air, from the place of the light: the world hangs the light of a candle well above its wick
    void                 setHeatOffset(const Tempest::Vec3& off) { heatOff = off; }
    const Tempest::Vec3& heatOffset() const { return heatOff; }

    Tempest::Vec3        dir() const { return ldir; }
    void                 setDir(const Tempest::Vec3& d);
    void                 setDir(float x,float y,float z);

    const Tempest::Vec3& color() const { return clr; }
    void                 setColor(const Tempest::Vec3& cl);
    void                 setColor(const std::vector<uint32_t>&      cl, float fps, bool smooth);
    void                 setColor(const std::vector<zenkit::Color>& cl, float fps, bool smooth);
    void                 setColor(const std::vector<Tempest::Vec3>& cl, float fps, bool smooth);

    void                 setPosition(const Tempest::Vec3& p) { pos = p; }
    const Tempest::Vec3& position() const { return pos; }

    float                range() const { return rgn; }
    void                 setRange(float r);
    void                 setRange(const std::vector<float>& rangeAniScale, float base, float fps, bool smooth);

    void                 setEnabled(bool e);
    void                 setDim(float d) { dimming = d; } // part of the brightness, a fire fades
    float                dim() const     { return dimming; }
    // lit without shadows: cheap, the light goes through walls
    void                 setShadowless(bool s) { noShadow = s; }
    bool                 isShadowless() const  { return noShadow; }
    // of something that is carried about, a torch in a hand
    void                 setCarried() { carried = true; }
    bool                 isCarried() const { return carried; }

    void                 update(uint64_t time);
    bool                 isDynamic() const;
    bool                 isEnabled() const;
    float                currentRange() const { return curRgn; }
    const Tempest::Vec3& currentColor() const { return curClr; }

    void                 setTimeOffset(uint64_t t);

    uint64_t             effectPrefferedTime() const;

    void                 setDebugName(std::string_view hint);
    std::string_view     debugName() const;

  private:
#ifndef NDEBUG
    std::string        dbgHint;
#endif

    Tempest::Vec3      ldir;
    Tempest::Vec3      clr;
    Tempest::Vec3      pos;
    float              rgn = 0;

    uint64_t           timeOff = 0;

    std::vector<float> rangeAniScale;
    uint64_t           rangeAniFPSInv = 0;
    bool               rangeSmooth = false;

    std::vector<Tempest::Vec3> colorAniList;
    uint64_t                   colorAniListFpsInv = 0;
    bool                       colorSmooth = false;

    Tempest::Vec3      curClr;
    float              curRgn = 0;

    bool               enable = true;
    float              dimming = 1;
    bool               noShadow = false;
    bool               carried  = false;
    Flame              flameKind = Flame::None;
    float              flameSz   = 1;
    Tempest::Vec3      heatOff;
  };

