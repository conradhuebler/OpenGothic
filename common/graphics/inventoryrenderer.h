#pragma once

#include <Tempest/Device>
#include <Tempest/Matrix4x4>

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
    // The character as he stands there, with what he wears and carries, turned by "angle" degrees
    void drawDoll(int x, int y, int w, int h, Npc& npc, float angle);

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

    SceneGlobals     scene;
    VisualObjects    visual;
    MeshObjects      itmGroup;
    std::vector<Itm> items;
  };

