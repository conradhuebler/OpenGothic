#pragma once

#include <Tempest/Device>
#include <Tempest/Matrix4x4>

#include "meshobjects.h"
#include "sceneglobals.h"
#include "visualobjects.h"

class Item;

class InventoryRenderer {
  public:
    InventoryRenderer();

    static Tempest::Vec3 itemRotation(const zenkit::IItem& itData);

    void draw(Tempest::Encoder<Tempest::CommandBuffer>& cmd);

    void reset(bool full=false);
    void drawItem(int x, int y, int w, int h, const Item &item);
    // Fills the square and turns since the given time, in front of everything else
    void drawPreview(int x, int y, int size, const Item& item, uint64_t since);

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

    SceneGlobals     scene;
    VisualObjects    visual;
    MeshObjects      itmGroup;
    std::vector<Itm> items;
  };

