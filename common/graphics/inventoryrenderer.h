#pragma once

#include <Tempest/Device>
#include <Tempest/Matrix4x4>

#include <memory>
#include <string>

#include "mesh/animationsolver.h"
#include "mesh/pose.h"

#include "meshobjects.h"
#include "sceneglobals.h"
#include "visualobjects.h"
#include "resources.h"

class Item;
class Npc;

class InventoryRenderer {
  public:
    InventoryRenderer();

    static Tempest::Vec3 itemRotation(const zenkit::IItem& itData);

    void draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd);

    void reset(bool full=false);
    void drawItem(int x, int y, int w, int h, const Item &item);
    // Fills the square and turns since the given time, in front of everything else
    void drawPreview(int x, int y, int size, const Item& item, uint64_t since);
    // The character with what he wears and carries, turned by "angle" degrees. "own": he moves by the clock of the
    // screen (the world stands still), else as he does in the world
    void drawDoll(int x, int y, int w, int h, Npc& npc, float angle, bool own);
    // the doll eats, drinks or opens the item (only with "own")
    void dollUse(Npc& npc, std::string_view scheme, std::string_view visual, int32_t material);

  private:
    struct PerFrame {
      Tempest::Matrix4x4 mvp;
      };

    struct Itm {
      MeshObjects::Mesh  mesh;
      Tempest::Matrix4x4 viewMat;
      int      x=0, y=0, w=0, h=0;
      bool     preview = false;
      uint64_t since   = 0;
      };

    struct DollPart {
      const Tempest::Texture2d*                     tex  = nullptr;
      const Tempest::VertexBuffer<Resources::Vertex>*  vbo  = nullptr;
      const Tempest::VertexBuffer<Resources::VertexA>* skin = nullptr;
      const Tempest::IndexBuffer<uint32_t>*         ibo  = nullptr;
      size_t                                        first = 0, count = 0;
      Tempest::Matrix4x4                            mvp;
      };

    struct Doll {
      int                    x=0, y=0, w=0, h=0;
      std::vector<DollPart>  parts;
      Tempest::StorageBuffer bones;
      };
    Doll             doll;

    // the doll of the screen, apart from the character in the world
    struct Actor {
      std::unique_ptr<Pose> pose;
      AnimationSolver       solver;
      uint64_t              events = 0;    // barrier of the animation events
      uint64_t              since  = 0;    // start of the item animation; 0 while idle
      std::string           visual;        // of the item used
      int32_t               material = 0;
      std::string           slot;          // bone that holds it; empty while not in the hand
      };
    Actor            actor;

    void startActor(Npc& npc);
    void tickActor (Npc& npc);

    SceneGlobals     scene;
    VisualObjects    visual;
    MeshObjects      itmGroup;
    std::vector<Itm> items;
    MeshObjects::Mesh hand; // what the doll holds
  };

